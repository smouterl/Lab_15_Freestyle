#include <ncurses.h>
#include <stdlib.h>

#define NUM_ITEMS 3

// Function to display a popup input box and return the entered amount
double prompt_amount(const char *label) {
    int max_y, max_x;
    getmaxyx(stdscr, max_y, max_x);

    int box_h = 5;
    int box_w = 42;
    int start_y = (max_y - box_h) / 2;
    int start_x = (max_x - box_w) / 2;

    // 1. Create and draw the popup window
    WINDOW *popup = newwin(box_h, box_w, start_y, start_x);
    box(popup, 0, 0);
    mvwprintw(popup, 2, 2, "%s", label);
    wrefresh(popup);

    // 2. Enable typing visibility and cursor
    echo();
    curs_set(1);

    // 3. Read string inside the popup window right after the label
    char input[32];
    mvwgetnstr(popup, 2, 2 + (int)__builtin_strlen(label), input, sizeof(input) - 1);

    // 4. Restore hidden input modes and destroy popup window
    noecho();
    curs_set(0);
    delwin(popup);

    // Convert string to double (returns 0.0 if invalid)
    return strtod(input, NULL);
}




int main() {
    initscr();
    cbreak();
    noecho();
    keypad(stdscr, TRUE);
    curs_set(0);

    const char *options[NUM_ITEMS] = {
        "Deposit",
        "Withdraw",
        "Exit"
    };

    int highlight = 0;
    double balance = 1000.00;
    char status_msg[64] = "";
    int ch;

    while (1) {
        clear();
        mvprintw(1, 2, "Current Balance: $%.2f", balance);
        mvprintw(2, 2, "Use Up/Down arrows and press Enter:");

        // Draw menu options
        for (int i = 0; i < NUM_ITEMS; i++) {
            if (i == highlight) {
                attron(A_REVERSE);
            }
            mvprintw(4 + i, 4, " %s ", options[i]);
            if (i == highlight) {
                attroff(A_REVERSE);
            }
        }

        // Show feedback message below menu
        if (status_msg[0] != '\0') {
            mvprintw(8, 2, "%s", status_msg);
        }

        refresh();

        ch = getch();
        switch (ch) {
            case KEY_UP:
                highlight = (highlight - 1 + NUM_ITEMS) % NUM_ITEMS;
                break;
            case KEY_DOWN:
                highlight = (highlight + 1) % NUM_ITEMS;
                break;
            case '\n':
            case '\r':
            case KEY_ENTER:
                if (highlight == 0) { // Deposit
                    double amount = prompt_amount("Enter deposit amount: ");
                    if (amount > 0) {
                        balance += amount;
                        snprintf(status_msg, sizeof(status_msg), "Deposited $%.2f!", amount);
                    } else {
                        snprintf(status_msg, sizeof(status_msg), "Invalid deposit amount.");
                    }
                } else if (highlight == 1) { // Withdraw
                    double amount = prompt_amount("Enter withdraw amount: ");
                    if (amount > 0 && amount <= balance) {
                        balance -= amount;
                        snprintf(status_msg, sizeof(status_msg), "Withdrew $%.2f!", amount);
                    } else {
                        snprintf(status_msg, sizeof(status_msg), "Invalid or insufficient funds.");
                    }
                } else if (highlight == 2) { // Exit
                    endwin();
                    return 0;
                }
                break;
        }
    }

    endwin();
    return 0;
}
