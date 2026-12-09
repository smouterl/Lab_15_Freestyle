// gcc stuff.c -o stuff -lncurses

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

void account_menu(Account_data *account, int account_num);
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
        fprintf(stderr, "Could not allocate account data.\n");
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
    

    initscr();
    cbreak();
    noecho();
    keypad(stdscr, TRUE);
    curs_set(0);

    // Show login window BEFORE anything else
    char username_input[50];
    if (!login_screen(username_input, sizeof(username_input))) {
        endwin();
        free(account.accounts);
        free(account.transactions);
        return 1;
    }

    int highlight = 0;
    int ch;

    // *********************************************************************

    while (1) {
        clear();
        attroff(A_REVERSE);
        mvprintw(0, 2, "User: %s", username_input);
        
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
<<<<<<< HEAD
                highlight = (highlight - 1 + account.account_count+1) % (account.account_count+1);
=======
                highlight = (highlight - 1 + account.account_count + 1) % (account.account_count + 1);
>>>>>>> 3a8ede9 (Add account data handling and improve login functionality)
                break;
            case KEY_DOWN:
                highlight = (highlight + 1) % (account.account_count+1);
                break;
            case '\n':
            case '\r':
            case KEY_ENTER:
<<<<<<< HEAD
                account_menu(&account, highlight);
            break;
=======
                if (highlight < account.account_count) {
                    account_menu(account.accounts[highlight][0], atof(account.accounts[highlight][1]));
                } else {
                    endwin();
                    free(account.accounts);
                    free(account.transactions);
                    return 0;
                }
                break;
>>>>>>> 3a8ede9 (Add account data handling and improve login functionality)
        }
    }

    endwin();
    return 0;
}
// *****************************************************************************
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
// *****************************************************************************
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
<<<<<<< HEAD
// *****************************************************************************
// Displays the login popup before anything else; returns 1 on success
=======



/* Returns 1 when the user logs in or creates an account, 0 on exit/error. */
>>>>>>> 3a8ede9 (Add account data handling and improve login functionality)
int login_screen(char *logged_in_user, int max_user_len) {
    enum { BOX_H = 12, BOX_W = 66 };
    char password[50];
    char file_user[50], file_password[50];
    FILE *file = fopen("accounts.txt", "a+");
    if (file == NULL) {
        clear();
        mvprintw(1, 1, "Cannot open accounts.txt: %s", strerror(errno));
        mvprintw(3, 1, "Press any key to exit.");
        refresh();
        getch();
        return 0;
    }

    if (LINES < BOX_H || COLS < BOX_W) {
        fclose(file);
        clear();
        mvprintw(0, 0, "Terminal must be at least %d columns by %d rows.", BOX_W, BOX_H);
        refresh();
        getch();
        return 0;
    }

    WINDOW *win = newwin(BOX_H, BOX_W, (LINES - BOX_H) / 2, (COLS - BOX_W) / 2);
    if (win == NULL) {
        fclose(file);
        return 0;
    }
    keypad(win, TRUE);

    while (1) {
        werase(win);
        box(win, 0, 0);
        mvwprintw(win, 1, 25, "=== LOGIN ===");
        mvwprintw(win, 3, 3, "Username: ");
        mvwprintw(win, 5, 3, "Password: ");
        wrefresh(win);
        echo();
        curs_set(1);
        int input_result = mvwgetnstr(win, 3, 13, logged_in_user, max_user_len - 1);
        noecho();
        if (input_result == ERR) break;
        wmove(win, 5, 13);
        wrefresh(win);
        get_masked_password(win, 5, 13, password, sizeof(password));

        if (logged_in_user[0] == '\0' || password[0] == '\0' ||
            strpbrk(logged_in_user, " \t\r\n") || strpbrk(password, " \t\r\n")) {
            mvwprintw(win, 7, 3, "Enter a username and password without spaces.");
            mvwprintw(win, 9, 3, "Press any key to try again.");
            wrefresh(win);
            wgetch(win);
            continue;
        }

        rewind(file);
        int found = 0;
        while (fscanf(file, "%49s %49s", file_user, file_password) == 2) {
            if (strcmp(logged_in_user, file_user) == 0) {
                found = 1;
                break;
            }
        }
        if (ferror(file)) {
            mvwprintw(win, 7, 3, "Error reading accounts.txt. Press any key.");
            wrefresh(win);
            wgetch(win);
            break;
        }
        if (found && strcmp(password, file_password) == 0) {
            fclose(file);
            delwin(win);
            clear();
            refresh();
            return 1;
        }
        if (found) {
            mvwprintw(win, 7, 3, "Incorrect password. Press any key to try again.");
            wrefresh(win);
            wgetch(win);
            continue;
        }

        mvwprintw(win, 7, 3, "Username not found. Create an account? (y/n): ");
        wrefresh(win);
        int choice = wgetch(win);
        if (choice != 'y' && choice != 'Y') {
            mvwprintw(win, 9, 3, "Press any key to try again, or q to exit.");
            wrefresh(win);
            choice = wgetch(win);
            if (choice == 'q' || choice == 'Q') break;
            continue;
        }
        /* a+ writes always append; positioning also switches from reading to writing. */
        if (fseek(file, 0, SEEK_END) != 0 ||
            fprintf(file, "%s %s\n", logged_in_user, password) < 0 ||
            fflush(file) == EOF) {
            mvwprintw(win, 9, 3, "Error saving account. Press any key to exit.");
            wrefresh(win);
            wgetch(win);
            break;
        }
        fclose(file);
        delwin(win);
        clear();
        refresh();
        return 1;
    }
    fclose(file);
    delwin(win);
    return 0;
}
// *****************************************************************************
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
// *****************************************************************************
int transferMoney(Account_data *account, int currentAccount) {
    if (account == NULL || account->accounts == NULL ||
        currentAccount < 0 || currentAccount >= account->account_count ||
        account->account_count < 2) {
        return -1;
    }

    /* Start on an account other than the current one. */
    int destination = (currentAccount == 0) ? 1 : 0;
    int ch;

    /* Select the destination account. */
    while (1) {
        clear();
        mvprintw(1, 2, "Transfer from: %s",
                 account->accounts[currentAccount][0]);
        mvprintw(3, 2, "Select a destination account:");

        for (int i = 0; i < account->account_count; i++) {
            if (i == currentAccount) {
                continue;
            }

            if (i == destination) {
                attron(A_REVERSE);
            }

            mvprintw(5 + i, 4, "%s : $%s",
                     account->accounts[i][0],
                     account->accounts[i][1]);

            if (i == destination) {
                attroff(A_REVERSE);
            }
        }

        mvprintw(6 + account->account_count, 2,
                 "Use Up/Down and Enter. Press Esc to cancel.");
        refresh();

        ch = getch();

        if (ch == KEY_UP) {
            do {
                destination = (destination - 1 + account->account_count)
                              % account->account_count;
            } while (destination == currentAccount);
        } else if (ch == KEY_DOWN) {
            do {
                destination = (destination + 1) % account->account_count;
            } while (destination == currentAccount);
        } else if (ch == 27) {
            return 0; /* Cancelled */
        } else if (ch == '\n' || ch == '\r' || ch == KEY_ENTER) {
            break;
        }
    }

    if (account->accounts[currentAccount][1] == NULL ||
        account->accounts[destination][1] == NULL) {
        return -1;
    }

    /* Ask how much to transfer. */
    char input[32] = {0};

    clear();
    mvprintw(2, 2, "Transfer to: %s",
             account->accounts[destination][0]);
    mvprintw(4, 2, "Enter amount: ");
    refresh();

    echo();
    curs_set(1);
    int inputResult = getnstr(input, sizeof(input) - 1);
    noecho();
    curs_set(0);

    char *end;
    double amount = strtod(input, &end);

    /* Allow up to two digits after the decimal point. */
    char *decimal = strchr(input, '.');
    if (inputResult == ERR || end == input || *end != '\0' ||
        !isfinite(amount) || amount <= 0 ||
        (decimal != NULL && strlen(decimal + 1) > 2)) {
        mvprintw(6, 2, "Invalid amount. Press any key.");
        refresh();
        getch();
        return -1;
    }

    double sourceBalance =
        strtod(account->accounts[currentAccount][1], &end);
    if (*end != '\0' || !isfinite(sourceBalance)) {
        return -1;
    }

    double destinationBalance =
        strtod(account->accounts[destination][1], &end);
    if (*end != '\0' || !isfinite(destinationBalance)) {
        return -1;
    }

    if (amount > sourceBalance) {
        mvprintw(6, 2, "Insufficient funds. Press any key.");
        refresh();
        getch();
        return -1;
    }

    /* Format the two new balances as strings. */
    char newSource[64];
    char newDestination[64];

    int sourceLength = snprintf(newSource, sizeof(newSource), "%.2f",
                                sourceBalance - amount);
    int destinationLength = snprintf(newDestination, sizeof(newDestination),
                                     "%.2f", destinationBalance + amount);

    if (sourceLength < 0 || sourceLength >= (int)sizeof(newSource) ||
        destinationLength < 0 ||
        destinationLength >= (int)sizeof(newDestination)) {
        return -1;
    }

    char *sourceCopy = malloc(strlen(newSource) + 1);
    char *destinationCopy = malloc(strlen(newDestination) + 1);

    if (sourceCopy == NULL || destinationCopy == NULL) {
        free(sourceCopy);
        free(destinationCopy);
        return -1;
    }

    strcpy(sourceCopy, newSource);
    strcpy(destinationCopy, newDestination);

    account->accounts[currentAccount][1] = sourceCopy;
    account->accounts[destination][1] = destinationCopy;

    mvprintw(6, 2, "Transfer successful. Press any key.");
    refresh();
    getch();

    return 1; /* Successful */
}
// *****************************************************************************
void account_menu(Account_data *account, int account_num) {
    const char *actions[] = {
        "Deposit",
        "Withdraw",
        "Transfer",
        "Exit"
    };
    const int num_actions = sizeof(actions) / sizeof(actions[0]);
    int highlight = 0;
    int ch;
    char status_msg[64] = "";

    while (1) {
        clear();
        mvprintw(1, 2, "%s Account", account->accounts[account_num][0]);
        mvprintw(3, 2, "Balance: $%s", account->accounts[account_num][1]);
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
                        snprintf(account->accounts[account_num][1], sizeof(account->accounts[account_num][1]), "%.2f", atof(account->accounts[account_num][1]) + amount);
                        snprintf(status_msg, sizeof(status_msg), "Deposited $%.2f.", amount);
                    } else {
                        snprintf(status_msg, sizeof(status_msg), "Invalid deposit amount.");
                    }
                } else if (highlight == 1) {
                    double amount = prompt_amount("Enter withdraw amount: ");
                    if (amount > 0 && amount <= atof(account->accounts[account_num][1])) {
                        snprintf(account->accounts[account_num][1], sizeof(account->accounts[account_num][1]), "%.2f", atof(account->accounts[account_num][1]) - amount);
                        snprintf(status_msg, sizeof(status_msg), "Withdrew $%.2f.", amount);
                    } else {
                        snprintf(status_msg, sizeof(status_msg), "Invalid or insufficient funds.");
                    }
                } else if (highlight == 2) {
                    // TODO: implement transfer functionality 
                    transferMoney(account, account_num);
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