
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <netdb.h>
#include <netinet/ip.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <ncurses.h>
#include <errno.h>
#include <math.h>
#include <ctype.h>

#define MAX 256
#define MAX_ACCOUNTS 10
#define MAX_TRANSACTION_HISTORY 256

// Function prototypes
void account_menu(const char *account_name, double *balance);
int login_screen(char *logged_in_user, int max_user_len);
void get_masked_password(WINDOW *win, int y, int x,
                         char *buf, int max_len);
void lineDrawer(int y);
double prompt_amount(const char *label);

// Account structure
typedef struct {
    char *username[MAX];
    char *password[MAX];
    char *accounts[MAX_ACCOUNTS][2];
    char *transactions[MAX_ACCOUNTS][MAX_TRANSACTION_HISTORY];
    double balances[MAX_ACCOUNTS];
    int account_count;
} Account_data;


int main(void) {

    initscr();
    cbreak();
    noecho();
    keypad(stdscr, TRUE);
    curs_set(0);

    Account_data account = {0};

    account.username[0] = "admin";
    account.password[0] = "1234";

    account.accounts[0][0] = "Checking";
    account.accounts[1][0] = "Savings";

    account.balances[0] = 1000.00;
    account.balances[1] = 2000.00;

    account.account_count = 2;

    // Display login screen
    char username_input[32];

    if (!login_screen(username_input, sizeof(username_input))) {
        endwin();
        return EXIT_FAILURE;
    }

    int highlight = 0;
    int ch;

    // Include the Exit option
    int num_items = account.account_count + 1;

    while (1) {

        clear();
        attroff(A_REVERSE);

        // Display username
        mvprintw(0, 2, "User: %s", username_input);

        // Draw horizontal separator
        lineDrawer(1);

        // Display accounts
        for (int i = 0; i < account.account_count; i++) {

            if (highlight == i) {
                attron(A_REVERSE);
            }

            mvprintw(i + 2, 2, "%-15s : $%10.2f",
                     account.accounts[i][0],
                     account.balances[i]);

            attroff(A_REVERSE);
        }

        // Display Exit option
        if (highlight == account.account_count) {
            attron(A_REVERSE);
        }

        mvprintw(account.account_count + 2, 2, "Exit");

        attroff(A_REVERSE);

        // Draw another separator
        lineDrawer(account.account_count + 3);

        mvprintw(account.account_count + 5, 2,
                 "Use Up/Down arrows and press Enter.");

        refresh();

        ch = getch();

        switch (ch) {

            case KEY_UP:
                highlight =
                    (highlight - 1 + num_items) % num_items;
                break;

            case KEY_DOWN:
                highlight =
                    (highlight + 1) % num_items;
                break;

            case '\n':
            case '\r':
            case KEY_ENTER:

                if (highlight < account.account_count) {

                    account_menu(
                        account.accounts[highlight][0],
                        &account.balances[highlight]
                    );

                } else {

                    endwin();
                    return EXIT_SUCCESS;
                }

                break;
        }
    }

    endwin();
    return EXIT_SUCCESS;
}


// Draw a horizontal line at the specified row
void lineDrawer(int y) {

    int yMax = getmaxy(stdscr);
    int xMax = getmaxx(stdscr);

    if (y >= 0 && y < yMax && xMax > 2) {
        mvhline(y, 1, ACS_HLINE, xMax - 2);
    }
}


// Read password and display '*' characters
void get_masked_password(WINDOW *win, int y, int x,
                         char *buf, int max_len) {

    int i = 0;
    int ch;

    noecho();
    curs_set(1);

    while (1) {

        ch = wgetch(win);

        if (ch == '\n' || ch == '\r' || ch == KEY_ENTER) {

            break;

        } else if (ch == KEY_BACKSPACE ||
                   ch == 127 ||
                   ch == '\b') {

            if (i > 0) {

                i--;

                mvwaddch(win, y, x + i, ' ');
                wmove(win, y, x + i);

                wrefresh(win);
            }

        } else if (ch >= 32 &&
                   ch <= 126 &&
                   i < max_len - 1) {

            buf[i++] = (char)ch;

            mvwaddch(win, y, x + i - 1, '*');

            wrefresh(win);
        }
    }

    buf[i] = '\0';

    curs_set(0);
}


// Display login popup
int login_screen(char *logged_in_user, int max_user_len) {

    int max_y, max_x;

    getmaxyx(stdscr, max_y, max_x);

    int box_h = 9;
    int box_w = 44;

    if (max_y < box_h || max_x < box_w) {
        return 0;
    }

    int start_y = (max_y - box_h) / 2;
    int start_x = (max_x - box_w) / 2;

    WINDOW *login_win =
        newwin(box_h, box_w, start_y, start_x);

    if (login_win == NULL) {
        return 0;
    }

    keypad(login_win, TRUE);

    char password[32];

    int input_limit = box_w - 15;

    int username_limit = max_user_len - 1;

    if (username_limit > input_limit) {
        username_limit = input_limit;
    }

    while (1) {

        werase(login_win);

        box(login_win, 0, 0);

        mvwprintw(login_win, 1, 14, "=== LOGIN ===");

        mvwhline(login_win, 2, 1, ACS_HLINE, box_w - 2);

        mvwprintw(login_win, 3, 3, "Username: ");
        mvwprintw(login_win, 5, 3, "Password: ");

        wrefresh(login_win);

        // Read username
        echo();
        curs_set(1);

        mvwgetnstr(login_win, 3, 13,
                   logged_in_user, username_limit);

        noecho();

        // Move cursor to password field
        wmove(login_win, 5, 13);

        wrefresh(login_win);

        // Read masked password
        get_masked_password(login_win, 5, 13,
                            password, input_limit + 1);

        // Validate login credentials
        if (strcmp(logged_in_user, "admin") == 0 &&
            strcmp(password, "1234") == 0) {

            delwin(login_win);

            clear();
            refresh();

            return 1;

        } else {

            mvwprintw(login_win, 7, 3,
                      "Invalid login! Press any key...");

            wrefresh(login_win);

            wgetch(login_win);
        }
    }
}


// Display popup for deposit or withdrawal amount
double prompt_amount(const char *label) {

    int max_y, max_x;

    getmaxyx(stdscr, max_y, max_x);

    int box_h = 5;
    int box_w = 42;

    if (max_y < box_h || max_x < box_w) {
        return -1.0;
    }

    int start_y = (max_y - box_h) / 2;
    int start_x = (max_x - box_w) / 2;

    WINDOW *popup =
        newwin(box_h, box_w, start_y, start_x);

    if (popup == NULL) {
        return -1.0;
    }

    keypad(popup, TRUE);

    box(popup, 0, 0);

    mvwprintw(popup, 1, 2, "%s", label);
    mvwprintw(popup, 2, 2, "$");

    wrefresh(popup);

    echo();
    curs_set(1);

    char input[32] = {0};

    int result = mvwgetnstr(popup, 2, 3,
                            input, sizeof(input) - 1);

    noecho();
    curs_set(0);

    delwin(popup);

    if (result == ERR) {
        return -1.0;
    }

    // Validate numeric input
    char *end;
    errno = 0;

    double amount = strtod(input, &end);

    if (end == input || errno == ERANGE) {
        return -1.0;
    }

    while (isspace((unsigned char)*end)) {
        end++;
    }

    if (*end != '\0' || !isfinite(amount)) {
        return -1.0;
    }

    return amount;
}


// Display individual account menu
void account_menu(const char *account_name, double *balance) {

    const char *actions[] = {
        "Deposit",
        "Withdraw",
        "Check Balance",
        "Exit"
    };

    const int num_actions =
        sizeof(actions) / sizeof(actions[0]);

    int highlight = 0;
    int ch;

    char status_msg[64] = "";

    while (1) {

        clear();
        attroff(A_REVERSE);

        mvprintw(0, 2, "%s Account", account_name);

        lineDrawer(1);

        mvprintw(3, 2, "Balance: $%.2f", *balance);

        lineDrawer(4);

        mvprintw(5, 2, "Select an action:");

        // Display menu options
        for (int i = 0; i < num_actions; i++) {

            if (i == highlight) {
                attron(A_REVERSE);
            }

            mvprintw(7 + i, 4, " %-15s ", actions[i]);

            attroff(A_REVERSE);
        }

        lineDrawer(11);

        // Display transaction status
        if (status_msg[0] != '\0') {

            mvprintw(12, 2, "%s", status_msg);
        }

        mvprintw(14, 2,
                 "Use Up/Down arrows and press Enter.");

        refresh();

        ch = getch();

        switch (ch) {

            case KEY_UP:

                highlight =
                    (highlight - 1 + num_actions) % num_actions;

                break;

            case KEY_DOWN:

                highlight =
                    (highlight + 1) % num_actions;

                break;

            case '\n':
            case '\r':
            case KEY_ENTER:

                // Deposit
                if (highlight == 0) {

                    double amount =
                        prompt_amount("Enter deposit amount:");

                    if (amount > 0 &&
                        isfinite(*balance + amount)) {

                        *balance += amount;

                        snprintf(status_msg,
                                 sizeof(status_msg),
                                 "Deposited $%.2f.",
                                 amount);

                    } else {

                        snprintf(status_msg,
                                 sizeof(status_msg),
                                 "Invalid deposit amount.");
                    }

                // Withdraw
                } else if (highlight == 1) {

                    double amount =
                        prompt_amount("Enter withdraw amount:");

                    if (amount > 0 && amount <= *balance) {

                        *balance -= amount;

                        snprintf(status_msg,
                                 sizeof(status_msg),
                                 "Withdrew $%.2f.",
                                 amount);

                    } else {

                        snprintf(status_msg,
                                 sizeof(status_msg),
                                 "Invalid or insufficient funds.");
                    }

                // Check balance
                } else if (highlight == 2) {

                    snprintf(status_msg,
                             sizeof(status_msg),
                             "%s balance: $%.2f",
                             account_name,
                             *balance);

                // Exit account menu
                } else {

                    return;
                }

                break;
        }
    }
}
