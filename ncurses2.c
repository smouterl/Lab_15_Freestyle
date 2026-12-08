#include <ncurses.h>

int main(void) {
    // 1. Initialize ncurses mode
    initscr();
    cbreak();               // Disable line buffering (pass keystrokes immediately)
    noecho();               // Don't print typed characters to the screen
    keypad(stdscr, TRUE);   // Enable arrow keys and function keys
    curs_set(0);            // Hide the blinking cursor

    int y = 5, x = 10;
    int ch;

    // 2. Main event loop (press 'q' to quit)
    while (1) {
        clear(); // Clear the virtual screen buffer

        // Print instructions at top-left (row 0, col 0)
        mvprintw(0, 0, "Use arrow keys to move '@'. Press 'q' to quit.");

        // Print the player character at (y, x) — Note: Y (row) comes before X (col)
        mvaddch(y, x, '@');

        // Push buffer changes to the physical terminal screen
        refresh();

        // Wait for user keypress
        ch = getch();
        if (ch == 'q' || ch == 'Q') {
            break;
        }

        // Update coordinates based on arrow key input
        switch (ch) {
            case KEY_UP:    if (y > 1) y--; break;
            case KEY_DOWN:  if (y < LINES - 1) y++; break;
            case KEY_LEFT:  if (x > 0) x--; break;
            case KEY_RIGHT: if (x < COLS - 1) x++; break;
        }
    }

    // 3. Restore normal terminal settings before exiting
    endwin();
    return 0;
}
