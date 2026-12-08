#include <ncurses.h>

 //gcc ncursesTest.c -o ncursesTest -lncurses


int main() {
    // 1. Initialize ncurses and set up terminal modes
    initscr();              // Start curses mode
    cbreak();               // Disable line buffering (read keys immediately)
    noecho();               // Don't print user keystrokes to the screen
    keypad(stdscr, TRUE);   // Enable arrow keys and function keys
    curs_set(0);            // Hide the blinking cursor

    // 2. Draw to the screen buffer
    mvprintw(2, 4, "Hello, ncurses! Press any key to exit..."); // Move to (y=2, x=4) and print
    
    // 3. Push buffer changes to the visible terminal
    refresh();

    // 4. Wait for user input
    getch();

    // 5. Restore normal terminal settings and clean up memory
    endwin();
    return 0;
}
