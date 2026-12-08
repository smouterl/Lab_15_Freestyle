#include <ncurses.h>

#define NUM_ITEMS 4

int main() {
    initscr();
    cbreak();
    noecho();
    keypad(stdscr, TRUE);
    curs_set(0);

    const char *options[NUM_ITEMS] = {
        "Enable Wi-Fi",
        "Auto-Update",
        "Dark Mode",
        "Notifications"
    };
    int checked[NUM_ITEMS] = {0, 0, 0, 0}; // 0 = unchecked, 1 = checked
    int highlight = 0;                     // Currently hovered option
    int ch;

    while (1) {
        clear();
        mvprintw(1, 2, "Up/Down: navigate | Enter: toggle box | 'q': quit");

        for (int i = 0; i < NUM_ITEMS; i++) {
            int row = i + 3;

            // Highlight the currently selected row
            if (i == highlight) {
                attron(A_REVERSE);
            }

            // Draw the selection box [X] or [ ] with the label
            mvprintw(row, 4, "[%c] %s", checked[i] ? 'X' : ' ', options[i]);

            if (i == highlight) {
                attroff(A_REVERSE);
            }
        }

        refresh();

        ch = getch();
        if (ch == 'q' || ch == 'Q') {
            break;
        }

        switch (ch) {
            case KEY_UP:
                highlight = (highlight - 1 + NUM_ITEMS) % NUM_ITEMS; // Wrap to bottom
                break;
            case KEY_DOWN:
                highlight = (highlight + 1) % NUM_ITEMS;             // Wrap to top
                break;
            case '\n':
            case '\r':
            case KEY_ENTER:
                checked[highlight] = !checked[highlight];            // Toggle checkbox
                break;
        }
    }

    endwin();
    return 0;
}
