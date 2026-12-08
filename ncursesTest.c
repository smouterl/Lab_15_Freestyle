#include <ncurses.h>

int main() {
    initscr();
    cbreak();
    noecho();
    keypad(stdscr, TRUE);   // Required so arrow keys aren't read as raw escape codes
    curs_set(0);

    int max_y, max_x;
    getmaxyx(stdscr, max_y, max_x); // Get terminal dimensions

    // Start in the center of the screen
    int y = max_y / 2;
    int x = max_x / 2;
    int ch; // Must be 'int' because arrow key codes exceed 255

    while (1) {
        clear();
        mvprintw(0, 0, "Use arrow keys to move. Press 'q' to quit.");
        mvaddch(y, x, '@'); // Draw the player character
        refresh();

        ch = getch();
        if (ch == 'q' || ch == 'Q') {
            break;
        }

        switch (ch) {
            case KEY_UP:
                if (y > 1) y--;           // Keep below the instruction line
                break;
            case KEY_DOWN:
                if (y < max_y - 1) y++;
                break;
            case KEY_LEFT:
                if (x > 0) x--;
                break;
            case KEY_RIGHT:
                if (x < max_x - 1) x++;

                switch (ch) {
            case KEY_UP:
            // Handle up
            break;
            case '\n':
            case '\r':
            case KEY_ENTER:
         mvprintw(2, 0, "Enter key pressed!");
        break;
}

                break;
        }
    }

    endwin();
    return 0;
}
