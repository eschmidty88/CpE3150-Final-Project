#define F_CPU 16000000UL
#include <avr/io.h>
#include <avr/interrupt.h>
#include <util/delay.h>
#include <stdint.h>
#include <stdio.h>
#include <inttypes.h>
#include "UART.h"
#include "ADC.h"
#include "direction.h"

uint16_t ADC_val;


// Interface functions
Direction joystick_read(void); // one direction per push
void beep_move(void);
void beep_invalid(void);
void feedback_win(void); // LED0->LED3 in sequence + 3 beeps
void feedback_loss(void); // blink all LEDs + long beep
volatile uint8_t seconds_left; // decremented once per second by timer ISR
volatile uint16_t ms_count = 0;

// Game State
typedef enum {
	ST_MENU, ST_INSTRUCTIONS, ST_DIFFICULTY, ST_HIGHSCORE,
	ST_PLAYING, ST_WIN, ST_LOSS, ST_EXIT
} State;

// Move result enum
typedef enum { MOVE_INVALID, MOVE_OK, MOVE_TREASURE } MoveResult;

#define ROWS 8
#define COLS 12

const char maze_template[ROWS][COLS + 1] = {
	"############",
	"#P...#.....#",
	"#.##.#.###.#",
	"#.#..#...#.#",
	"#.#.####.#.#",
	"#...#....#.#",
	"###...##..T#",
	"############"
};

char maze[ROWS][COLS + 1]; // working copy tha resets each game
uint8_t player_r, player_c;
uint16_t moves;
uint8_t time_limit = 60; // default Medium
uint16_t best_moves = 0; // 0 = no high score yet

// INPUT: switches on PA0-PA4
void switches_init(void)
{
	DDRA  &= ~((1<<PA0) | (1<<PA1) | (1<<PA2) | (1<<PA3) | (1<<PA4)); // inputs
	PORTA |=  ((1<<PA0) | (1<<PA1) | (1<<PA2) | (1<<PA3) | (1<<PA4)); // pull-ups
   
    PORTD = 0xFF; // Start LEDs off
    PORTE |= (1 << PE5);
    DDRD |= 0xFF; // LEDS set to output
    DDRE |= (1<<PE5); 
    DDRE |= ((1 << PE4)); // Buzzer set to output
}

// Timer init
void timer0_init(void){
	TCCR0A = 0;
	TCCR0B = 0;
	TCCR0A |= (1 << WGM01);
	TCCR0B |= (1 << CS01) | (1 << CS00);
	TCNT0 = 0;
	OCR0A = 249; // 1 ms 
	TIMSK0 |= (1 << OCIE0A);
	sei();
}

ISR(TIMER0_COMPA_vect){
    if(++ms_count >= 1000){
        ms_count = 0;
        if (seconds_left > 0) seconds_left--;
    }
}

void uart_off(void) {
    _delay_ms(5); // let the last characters finish sending
    UCSR1B = 0; // PD2/PD3 are normal pins again
}

void uart_on(void) {
    PORTD |= (1 << PD2) | (1 << PD3); // LEDs off, TX line idles high
    UCSR1B = (1 << 4) | (1 << 3); // RX enable (bit 4), TX enable (bit 3): UART takes PD2/PD3 back
    _delay_ms(5); // let the line settle before printing
}

unsigned char Buttons_read(void){
	return (unsigned char)(~PINA) & 0x1F;   // PA0-PA4: bits 0-4
}

// Returns 1-5 for the pressed switch, -1 if none.
int8_t switch_read(void)
{
	unsigned char b = Buttons_read();
	if (b == 0) return -1;

	_delay_ms(20); // debounce
	b = Buttons_read();
	if (b == 0) return -1;

	while (Buttons_read() != 0) {} // wait for release
	_delay_ms(20); // debounce 

	for (int8_t i = 0; i < 5; i++) {
		if (b & (1 << i)) return i + 1;
	}
	return -1;
}

// Blocks until a switch is pressed, returns 1-5.
int8_t switch_wait(void)
{
	int8_t s;
	while ((s = switch_read()) == -1) { }
	return s;
}

// Maze
void load_maze(void)
{
	for (uint8_t r = 0; r < ROWS; r++) {
		for (uint8_t c = 0; c <= COLS; c++) {
			maze[r][c] = maze_template[r][c];
			if (maze[r][c] == 'P') {
				player_r = r;
				player_c = c;
			}
		}
	}
}

// Prints each row of the maze, then time left and move count.
void print_maze(void)
{
	char buf[32];

	for (uint8_t r = 0; r < ROWS; r++) {
		uart_print(maze[r]); 
		uart_print("\n");
	}

	snprintf(buf, sizeof(buf), "Time: %u s   Moves: %u\n",
	(unsigned)seconds_left, (unsigned)moves);
	uart_print(buf);
}

// Computes the new position from d.
// wall '#' or out of bounds: beep_invalid(), return MOVE_INVALID
// 'T': return MOVE_TREASURE
// '.': move P, moves++, beep_move(), return MOVE_OK
MoveResult try_move(Direction d)
{
	int8_t new_r = player_r;
	int8_t new_c = player_c;

	if (d == DIR_UP)
		new_r--;
	else if (d == DIR_DOWN)
		new_r++;
	else if (d == DIR_LEFT)
		new_c--;
	else if (d == DIR_RIGHT) 
		new_c++;
	else return MOVE_INVALID;

	// bounds first, then wall
	if (new_r < 0 || new_r >= ROWS || new_c < 0 || new_c >= COLS ||
	maze[new_r][new_c] == '#') {
		beep_invalid();
		return MOVE_INVALID;
	}

	char target = maze[new_r][new_c];

	maze[player_r][player_c] = '.';
	player_r = new_r;
	player_c = new_c;
	maze[player_r][player_c] = 'P';
	moves++;
	beep_move();

	if (target == 'T')
		return MOVE_TREASURE;
	else 
		return MOVE_OK;	
}

// SCREENS
State do_menu(void)
{
	uart_print("====================\n"
	           "    TREASURE HUNT\n"
	           "====================\n"
	           "1. Start Game\n"
	           "2. Instructions\n"
	           "3. Difficulty\n"
	           "4. High Score / Best Result\n"
	           "5. Exit\n");

	switch (switch_wait()) {
		case 1:  return ST_PLAYING;
		case 2:  return ST_INSTRUCTIONS;
		case 3:  return ST_DIFFICULTY;
		case 4:  return ST_HIGHSCORE;
		case 5:  return ST_EXIT;
		default: return ST_MENU;
	}
}

// Prints the rules, waits for any switch.
State do_instructions(void)
{
	uart_print("===== INSTRUCTIONS =====\n"
				"Goal: Move the player (you) to the treasure before time runs out!\n"
                "\n"
                "Key:\n"
                "  # wall\n"
                "  . open space\n"
                "  P player\n"
                "  T treasure\n"
                "\n"
                "Controls:\n"
                "  - Use the joystick to move up, down, left or right\n"
                "    moving one space at a time\n"
                "  - Use buttons (SW1-SW4 and SW6) to pick menu options\n"
                "\n"
                "Rules:\n"
                "  - Time limit: Easy 90 s, Medium 60 s, Hard 30 s\n"
                "    Change in the difficulty menu\n"
                "  - Moving into a wall triggers a low pitch beep and\n"
                "    and means the move was blocked\n"
                "  - Only valid moves count towards the move count\n"
                "  - Win by reaching T. Reaching T in the fewest\n"
                "    moves sets the high score\n"
                "  - Lose when the timer reaches 0\n"
				"\n"
                "Press any button to return to the menu.\n");
				
	switch_wait();
	return ST_MENU;
}

// Prints 1=Easy(90s) 2=Medium(60s) 3=Hard(30s), sets time_limit.
State do_difficulty(void)
{
	uart_print("===== Difficulty =====\n"
				"1. Easy (90s)\n"
				"2. Medium (60s)\n"
				"3. Hard (30s)\n"
				"4. Back\n");
				
	switch (switch_wait()){
		case 1: time_limit = 90; break;
		case 2: time_limit = 60; break;
		case 3: time_limit = 30; break;
		default: break;
	}
	return ST_MENU;
}

// Prints best_moves (or "No high score yet")
State do_highscore(void)
{
	uart_print("====== HIGH SCORE =====\n");
	
	if (best_moves > 0) {
		char buf[32];
		snprintf(buf, sizeof(buf), "Best Score: %u moves\n", (unsigned)best_moves);
		uart_print(buf);
	} else {
		uart_print("No high score yet\n");
	}
	
	uart_print("\nPress any button to return to the menu.\n");
	
	switch_wait();
	
	return ST_MENU;
}

State do_playing(void)
{
	moves = 0;
	seconds_left = time_limit;
	load_maze();
	print_maze();
   
	
    cli(); 
    ms_count = 0;
    seconds_left = time_limit; 
    timer0_init();
    
    while (1) {
		if (seconds_left == 0) {
			return ST_LOSS;
		}

		Direction d = joystick_read();
		if (d == DIR_NONE) {
			continue;
		}

		MoveResult r = try_move(d);
		if (r == MOVE_TREASURE) {
			return ST_WIN;
		}
		if (r == MOVE_OK) {
			print_maze();
		}
	}
}

// Win feedback
State do_win(void)
{
	uint8_t time_taken = time_limit - seconds_left;
    char buf[48];
    
    feedback_win();
   
    uart_print("===== YOU WIN! =====\n");
    snprintf(buf, sizeof(buf), "Moves %u\nTime: %u s\n", (unsigned)moves, (unsigned)time_taken);
    uart_print(buf);

    if (best_moves == 0 || moves < best_moves){
        best_moves = moves;
        uart_print("New high score!\n");
    }

    uart_print("\n1. Play Again\n2. Menu\n");
    while(1){
        switch (switch_wait()){
            case 1: return ST_PLAYING;
            case 2: return ST_MENU;
            default: break;
        }
    }
}

// Loss feedback
State do_loss(void)
{
	feedback_loss();

    uart_print("===== TIME'S UP! =====\n");

    uart_print("\n1. Play again\n2. Menu\n");
    while(1){
        switch (switch_wait()){
            case 1: return ST_PLAYING;
            case 2: return ST_MENU;
            default: break;
        }
    }
}

int main(void)
{
    UART_Init(9600);
    ADC_Init();
    switches_init();
	sei();

	State state = ST_MENU;

	while (1) {
		switch (state) {
			case ST_MENU: state = do_menu(); break;
			case ST_INSTRUCTIONS: state = do_instructions(); break;
			case ST_DIFFICULTY: state = do_difficulty(); break;
			case ST_HIGHSCORE: state = do_highscore(); break;
			case ST_PLAYING:  state = do_playing(); break;
			case ST_WIN: state = do_win(); break;
			case ST_LOSS: state = do_loss(); break;
			case ST_EXIT:
				uart_print("Goodbye!\n");
				while (1) { }   //halt
		}
	}
}


void beep_move(void) {
    // Valid Beep
    for (uint16_t i = 0; i < 100; i++){
        PORTE |= (1<<PE4);
        _delay_us(500);
        PORTE &= ~(1<<PE4);
        _delay_us(500);
    }
}
void beep_invalid(void) {
    // Invalid beep
    for (uint16_t i = 0; i < 150; i++){
        PORTE |= (1<<PE4);
        _delay_us(700);
        PORTE &= ~(1<<PE4);
        _delay_us(700);
    }
}
void feedback_win(void) {
    // 3 Short beats
    _delay_ms(1000);
    for (uint8_t i = 0; i < 3; i++){
        for (uint16_t i = 0; i < 100; i++){
            PORTE |= (1<<PE4);
            _delay_us(300);
            PORTE &= ~(1<<PE4);
            _delay_us(300);
        }
        
        _delay_ms(100);
    }

    uart_off();
   
    // LED Sequence
    PORTD &= ~(1 << PD0);
    _delay_ms(500);
    PORTD |= (1 << PD0);
    _delay_ms(500);

    PORTD &= ~(1 << PD1);
    _delay_ms(500);
    PORTD |= (1 << PD1);
    _delay_ms(500);

    PORTD &= ~(1 << PD2);
    _delay_ms(500);
    PORTD |= (1 << PD2);
    _delay_ms(500);

    PORTD &= ~(1 << PD3);
    _delay_ms(500);
    PORTD |= (1 << PD3);
    _delay_ms(500);
    
    uart_on();
}
void feedback_loss(void) {
    // Long beep
    for (uint16_t i = 0; i < 1000; i++){
        PORTE |= (1<<PE4);
        _delay_us(700);
        PORTE &= ~(1<<PE4);
        _delay_us(700);
    }

    uart_off();

    // Flash all LEDS
    for (uint8_t i = 0; i < 5; i++) {
        PORTD = 0x00;
        PORTE &= ~(1 << PE5);
        _delay_ms(250);
        PORTD = 0xFF;
        PORTE |= (1 << PE5);
        _delay_ms(250);
    }

    uart_on();
}



