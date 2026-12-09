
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

#define MAX 256
#define MAX_ACCOUNTS 10
#define MAX_TRNASACTION_HISTORY 256

typedef struct {
    char *username[MAX];
    char *password[MAX];
    char *(*accounts)[2];
    char *(*transactions)[MAX_TRNASACTION_HISTORY];
    int account_count;
    int account_capacity;
} Account_data;

void account_menu(const char *account_name, double balance);
int login_screen(char *logged_in_user, int max_user_len);
void get_masked_password(WINDOW *win, int y, int x, char *buf, int max_len);
int resize_accounts(Account_data *account);
void x_lineDrawer(int x);
void y_lineDrawer(int y);

int main() {

    Account_data account = {0};

    account.account_capacity = MAX_ACCOUNTS;

    account.accounts = calloc(account.account_capacity,
                          sizeof(*account.accounts));

    account.transactions = calloc(account.account_capacity,
                              sizeof(*account.transactions));

    if (account.accounts == NULL || account.transactions == NULL) {
        free(account.accounts);
        free(account.transactions);
        endwin();
        return 1;
    }
    
    *account.username = "admin";
    *account.password = "1234";
    account.accounts[0][0] = "checking";
    account.accounts[0][1] = "1000.00";
    account.accounts[1][0] = "savings";
    account.accounts[1][1] = "2000.00";
    account.account_count = 2;
    
    account.transactions[0][0] = "deposit";
    account.transactions[0][1] = "100.00";
    account.transactions[0][2] = "withdraw";
    account.transactions[0][3] = "100.00";
    account.transactions[1][0] = "deposit";
    account.transactions[1][1] = "1.00";
    account.transactions[1][2] = "withdraw";
    account.transactions[1][3] = "1.00";
    
    printf("temp\n");

    initscr();
    cbreak();
    noecho();
    keypad(stdscr, TRUE);
    curs_set(0);

    // Show login window BEFORE anything else
    char username_input[32];
    //login_screen(username_input, sizeof(username_input));

    int highlight = 0;
    double savings_balance = 100.00;
    double deposit_balance = 100.00;
    int ch;

    while (1) {
        clear();
        attroff(A_REVERSE);
        mvprintw(0, 2, "User: %s", *account.username);
        
        // offset for accounts info
        int accounts_offset = 3;
        for(int i = 0; i < account.account_count; i++) {
            if(highlight == i){
                attron(A_REVERSE);
            } else {
                attroff(A_REVERSE);
            }
            // print account && balence
            mvprintw(i+accounts_offset, 2, "%s : $%s", account.accounts[i][0], account.accounts[i][1]);
        }
        
        if(highlight == account.account_count){
            attron(A_REVERSE);
        } else {
            attroff(A_REVERSE);
        }
        mvprintw(account.account_count+accounts_offset, 2, "Exit");
        
        attroff(A_REVERSE);
        mvprintw(account.account_count+5, 2, "Use Up/Down arrows and press Enter.");
        
        refresh();

        
        if(highlight < account.account_count){
            int num_transactions = sizeof(account.transactions[0]) /
                       sizeof(account.transactions[0][0]);
            
            for(int i = 0; i < num_transactions; i+=2){

                if (account.transactions[highlight][i] == NULL ||
                    account.transactions[highlight][i + 1] == NULL) {
                break;
                }
                mvprintw(i+accounts_offset+1, 50, "%s : %s", account.transactions[highlight][i], account.transactions[highlight][i+1]);
            }
        }
        
        refresh();

        ch = getch();
        switch (ch) {
            case KEY_UP:
                highlight = (highlight - 1) % (account.account_count+1);
                break;
            case KEY_DOWN:
                highlight = (highlight + 1) % (account.account_count+1);
                break;
            case '\n':
            case '\r':
            case KEY_ENTER:
                if (highlight == 0) {
                    account_menu(account.accounts[highlight][0], atof(account.accounts[highlight][1]));
                } else if (highlight == 1) {
                    account_menu(account.accounts[highlight][0], atof(account.accounts[highlight][1]));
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


int resize_accounts(Account_data *account) {

    if ((double)account->account_count /
        account->account_capacity >= 0.8) {

        int old_capacity = account->account_capacity;
        int new_capacity = old_capacity * 2;

        void *temp = realloc(account->accounts,
                             new_capacity * sizeof(*account->accounts));

        if (temp == NULL) {
            return -1;
        }

        account->accounts = temp;

        temp = realloc(account->transactions,
                       new_capacity * sizeof(*account->transactions));

        if (temp == NULL) {
            return -1;
        }

        account->transactions = temp;

        // Initialize the newly allocated rows
        for (int i = old_capacity; i < new_capacity; i++) {
            memset(account->accounts[i], 0,
                   sizeof(account->accounts[i]));

            memset(account->transactions[i], 0,
                   sizeof(account->transactions[i]));
        }

        account->account_capacity = new_capacity;
    }

    return 0;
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

void account_menu(const char *account_name, double balance) {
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
        mvprintw(3, 2, "Balance: $%.2f", balance);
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
                        balance += amount;
                        snprintf(status_msg, sizeof(status_msg), "Deposited $%.2f.", amount);
                    } else {
                        snprintf(status_msg, sizeof(status_msg), "Invalid deposit amount.");
                    }
                } else if (highlight == 1) {
                    double amount = prompt_amount("Enter withdraw amount: ");
                    if (amount > 0 && amount <= balance) {
                        balance -= amount;
                        snprintf(status_msg, sizeof(status_msg), "Withdrew $%.2f.", amount);
                    } else {
                        snprintf(status_msg, sizeof(status_msg), "Invalid or insufficient funds.");
                    }
                } else if (highlight == 2) {
                    snprintf(status_msg, sizeof(status_msg), "%s balance: $%.2f",
                             account_name, balance);
                } else {
                    return;
                }
                break;
        }
    }
}

void y_lineDrawer(int y) {
    int xMax = getmaxx(stdscr);
    mvhline(y, 1, ACS_HLINE, xMax - 2);
}
void x_lineDrawer(int x) {
    int yMax = getmaxy(stdscr);
    mvvline(x, 1, ACS_VLINE, yMax - 2);
}