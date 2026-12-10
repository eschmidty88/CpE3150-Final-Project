#define F_CPU 16000000UL
#include <avr/io.h>
#include <avr/interrupt.h>
#include <util/delay.h>
#include <stdint.h>
#include <stdio.h>
#include <inttypes.h>
#include "UART.h"
#include "ADC.h"


uint16_t ADC_val;

// Direction enum
typedef enum { DIR_NONE, DIR_UP, DIR_DOWN, DIR_LEFT, DIR_RIGHT } Direction;

// Interface functions
void      uart_print(const char *s);
Direction joystick_read(void);       // one direction per push
void      beep_move(void);
void      beep_invalid(void);
void      feedback_win(void);        // LED0->LED3 in sequence + 3 beeps
void      feedback_loss(void);       // blink all LEDs + long beep
volatile uint8_t seconds_left;       // decremented once per second by timer ISR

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

char    maze[ROWS][COLS + 1]; // working copy, reset each game
uint8_t player_r, player_c;
uint16_t moves;
uint8_t time_limit = 60; // default Medium
uint16_t best_moves = 0; // 0 = no high score yet

// INPUT: switches on PA0-PA4
void switches_init(void)
{
	DDRA  &= ~((1<<PINA0) | (1<<PINA1) | (1<<PINA2) | (1<<PINA3) | (1<<PINA4)); // inputs
	PORTA |=  ((1<<PINA0) | (1<<PINA1) | (1<<PINA2) | (1<<PINA3) | (1<<PINA4)); // pull-ups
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

// MAZE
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
				"blah blah blah\n"
				"\nPress any button to return to the menu.\n");
				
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

// TODO: feedback_win(), print moves/time, update best_moves,
//       then 1 = play again (ST_PLAYING), 2 = menu (ST_MENU).
State do_win(void)
{
	return ST_MENU;
}

// TODO: feedback_loss(), print "Time's up!",
//       then 1 = play again (ST_PLAYING), 2 = menu (ST_MENU).
State do_loss(void)
{
	return ST_MENU;
}

// MAIN
int main(void)
{
    UART_Init();
    ADC_Init();
    switches_init();
	// TODO (teammate): uart_init(), joystick/ADC init, timer init, LED/buzzer init
	sei();

	State state = ST_MENU;

	while (1) {
		switch (state) {
			case ST_MENU:         state = do_menu();         break;
			case ST_INSTRUCTIONS: state = do_instructions(); break;
			case ST_DIFFICULTY:   state = do_difficulty();   break;
			case ST_HIGHSCORE:    state = do_highscore();    break;
			case ST_PLAYING:      state = do_playing();      break;
			case ST_WIN:          state = do_win();          break;
			case ST_LOSS:         state = do_loss();         break;
			case ST_EXIT:
				uart_print("Goodbye!\n");
				while (1) { }   // halt
		}
	}
}

// STUBS 
void uart_print(const char *s) { (void)s; }   // breakpoint here to see output

// Scripted moves for simulator testing: edit to try walls, wins, etc.
static const Direction test_moves[] = {
	DIR_LEFT,                        // into a wall (invalid)
	DIR_RIGHT, DIR_RIGHT, DIR_RIGHT, // valid moves
	DIR_NONE
};
static uint8_t test_idx = 0;

Direction joystick_read(void)
{
	Direction d = test_moves[test_idx];
	if (d != DIR_NONE) {
		test_idx++;
	}
	return d;
}

void beep_move(void)     { }
void beep_invalid(void)  { }
void feedback_win(void)  { }
void feedback_loss(void) { }





