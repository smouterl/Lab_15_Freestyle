#include <ncurses.h>
#include <stdlib.h>
#include <string.h>

#define NUM_ITEMS 3

// Reads a password character-by-character and displays '*' masks
void get_masked_password(WINDOW *win, int y, int x, char *buf, int max_len) {
    int i = 0;
    int ch;
    noecho();
    curs_set(1);

    while (1) {
        ch = wgetch(win);
        if (ch == '\n' || ch == '\r' || ch == KEY_ENTER) {
            break;
        } else if (ch == KEY_BACKSPACE || ch == 127 || ch == '\b') {
            if (i > 0) {
                i--;
                mvwaddch(win, y, x + i, ' '); // Erase the '*'
                wmove(win, y, x + i);         // Move cursor back
                wrefresh(win);
            }
        } else if (ch >= 32 && ch <= 126 && i < max_len - 1) {
            buf[i++] = (char)ch;
            mvwaddch(win, y, x + i - 1, '*'); // Print mask character
            wrefresh(win);
        }
    }
    buf[i] = '\0';
    curs_set(0);
}

// Displays the login popup before anything else; returns 1 on success
int login_screen(char *logged_in_user, int max_user_len) {
    int max_y, max_x;
    getmaxyx(stdscr, max_y, max_x);

    int box_h = 9;
    int box_w = 44;
    int start_y = (max_y - box_h) / 2;
    int start_x = (max_x - box_w) / 2;

    WINDOW *login_win = newwin(box_h, box_w, start_y, start_x);
    keypad(login_win, TRUE); // Enable backspace handling inside this window

    char password[32];

    while (1) {
        werase(login_win);
        box(login_win, 0, 0);
        mvwprintw(login_win, 1, 14, "=== LOGIN ===");
        mvwprintw(login_win, 3, 3, "Username: ");
        mvwprintw(login_win, 5, 3, "Password: ");
        wrefresh(login_win);

        // 1. Read Username (mvwgetnstr automatically stops when Enter is pressed)
        echo();
        curs_set(1);
        mvwgetnstr(login_win, 3, 13, logged_in_user, max_user_len - 1);
        noecho();

        // 2. Immediately move cursor down to the Password field
        wmove(login_win, 5, 13);
        wrefresh(login_win);

        // 3. Read Password right away (no extra wgetch needed)
        get_masked_password(login_win, 5, 13, password, sizeof(password));


        // 3. Check credentials (demo: user "admin", pass "1234")
        if (strcmp(logged_in_user, "admin") == 0 && strcmp(password, "1234") == 0) {
            delwin(login_win);
            clear();
            refresh();
            return 1;
        } else {
            mvwprintw(login_win, 7, 3, "Invalid login! Press any key...");
            wrefresh(login_win);
            wgetch(login_win);
        }
    }
}

double prompt_amount(const char *label) {
    int max_y, max_x;
    getmaxyx(stdscr, max_y, max_x);

    int box_h = 5;
    int box_w = 42;
    int start_y = (max_y - box_h) / 2;
    int start_x = (max_x - box_w) / 2;

    WINDOW *popup = newwin(box_h, box_w, start_y, start_x);
    box(popup, 0, 0);
    mvwprintw(popup, 2, 2, "%s", label);
    wrefresh(popup);

    echo();
    curs_set(1);

    char input[32];
    mvwgetnstr(popup, 2, 2 + (int)strlen(label), input, sizeof(input) - 1);

    noecho();
    curs_set(0);
    delwin(popup);

    return strtod(input, NULL);
}

void account_menu(const char *account_name, double *balance) {
    const char *actions[] = {
        "Deposit",
        "Withdraw",
        "Check Balance",
        "Exit"
    };
    const int num_actions = sizeof(actions) / sizeof(actions[0]);
    int highlight = 0;
    int ch;
    char status_msg[64] = "";

    while (1) {
        clear();
        mvprintw(1, 2, "%s Account", account_name);
        mvprintw(3, 2, "Balance: $%.2f", *balance);
        mvprintw(5, 2, "Select an action:");

        for (int i = 0; i < num_actions; i++) {
            if (i == highlight) {
                attron(A_REVERSE);
            }
            mvprintw(7 + i, 4, " %s ", actions[i]);
            if (i == highlight) {
                attroff(A_REVERSE);
            }
        }

        if (status_msg[0] != '\0') {
            mvprintw(12, 2, "%s", status_msg);
        }
        refresh();

        ch = getch();
        switch (ch) {
            case KEY_UP:
                highlight = (highlight - 1 + num_actions) % num_actions;
                break;
            case KEY_DOWN:
                highlight = (highlight + 1) % num_actions;
                break;
            case '\n':
            case '\r':
            case KEY_ENTER:
                if (highlight == 0) {
                    double amount = prompt_amount("Enter deposit amount: ");
                    if (amount > 0) {
                        *balance += amount;
                        snprintf(status_msg, sizeof(status_msg), "Deposited $%.2f.", amount);
                    } else {
                        snprintf(status_msg, sizeof(status_msg), "Invalid deposit amount.");
                    }
                } else if (highlight == 1) {
                    double amount = prompt_amount("Enter withdraw amount: ");
                    if (amount > 0 && amount <= *balance) {
                        *balance -= amount;
                        snprintf(status_msg, sizeof(status_msg), "Withdrew $%.2f.", amount);
                    } else {
                        snprintf(status_msg, sizeof(status_msg), "Invalid or insufficient funds.");
                    }
                } else if (highlight == 2) {
                    snprintf(status_msg, sizeof(status_msg), "%s balance: $%.2f",
                             account_name, *balance);
                } else {
                    return;
                }
                break;
        }
    }
}

int main() {
    initscr();
    cbreak();
    noecho();
    keypad(stdscr, TRUE);
    curs_set(0);

    // Show login window BEFORE anything else
    char username[32];
    login_screen(username, sizeof(username));

    int highlight = 0;
    double savings_balance = 100.00;
    double deposit_balance = 100.00;
    int ch;

    while (1) {
        clear();
        mvprintw(1, 2, "User: %s", username);
        if (highlight == 0) {
            attron(A_REVERSE);
        }
        mvprintw(3, 2, "Savings Account balance: $%.2f", savings_balance);
        if (highlight == 0) {
            attroff(A_REVERSE);
        }
        if (highlight == 1) {
            attron(A_REVERSE);
        }
        mvprintw(4, 2, "Deposit Account balance: $%.2f", deposit_balance);
        if (highlight == 1) {
            attroff(A_REVERSE);
        }
        if (highlight == 2) {
            attron(A_REVERSE);
        }
        mvprintw(6, 2, "Exit");
        if (highlight == 2) {
            attroff(A_REVERSE);
        }
        mvprintw(8, 2, "Use Up/Down arrows and press Enter.");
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
                if (highlight == 0) {
                    account_menu("Savings", &savings_balance);
                } else if (highlight == 1) {
                    account_menu("Deposit", &deposit_balance);
                } else {
                    endwin();
                    return 0;
                }
                break;
        }
    }

    endwin();
    return 0;
}
