#include <ncurses.h>

int main() {
    initscr();
    cbreak();
    noecho();
    keypad(stdscr, TRUE);
    curs_set(0);

    int max_y, max_x;
    getmaxyx(stdscr, max_y, max_x);

    int y = max_y / 2;
    int x = max_x / 2;
    int is_on = 1; // 1 = blinking light box ON, 0 = OFF
    int ch;

    while (1) {
        clear();
        mvprintw(0, 0, "Arrows: move | Enter: toggle light box | 'q': quit");

        if (is_on) {
            // A_REVERSE creates a solid filled block; A_BLINK makes it flash
            attron(A_REVERSE | A_BLINK);
            mvaddch(y, x, ' ');
            attroff(A_REVERSE | A_BLINK);
        } else {
            // Draw an unlit box outline when toggled off
            mvaddch(y, x, ACS_BULLET); // Or use 'o' / '#'
        }

        refresh();

        ch = getch();
        if (ch == 'q' || ch == 'Q') {
            break;
        }

        switch (ch) {
            case KEY_UP:
                if (y > 1) y--;
                break;
            case KEY_DOWN:
                if (y < max_y - 1) y++;
                break;
            case KEY_LEFT:
                if (x > 0) x--;
                break;
            case KEY_RIGHT:
                if (x < max_x - 1) x++;
                break;
            case '\n':
            case '\r':
            case KEY_ENTER:
                is_on = !is_on; // Toggle between on and off
                break;
        }
    }

    endwin();
    return 0;
}
