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
#include <time.h>

#define MAX 256
#define MAX_ACCOUNTS 10
#define MAX_TRNASACTION_HISTORY 256
#define BALANCE_SIZE 64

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
int get_masked_password(WINDOW *win, int y, int x, char *buf, int max_len);
int resize_accounts(Account_data *account);
void createNewAccount(Account_data *account);
void x_lineDrawer(int x);
void y_lineDrawer(int y);

/* Append successful transactions to transaction_log.txt.
   Transfers write one entry for each account. */
static int log_transaction(const char *account_name, const char *action,
                           double amount, const char *new_balance,
                           const char *other_account, const char *other_action,
                           const char *other_balance) {
    time_t now = time(NULL);
    struct tm *local = localtime(&now);
    char timestamp[32];
    if (local == NULL || strftime(timestamp, sizeof(timestamp),
                                  "%a %b %e %H:%M:%S %Y\n", local) == 0) {
        return -1;
    }

    FILE *log = fopen("transaction_log.txt", "a");
    if (log == NULL) return -1;

    int failed = fprintf(log, "%s\n - Account: %s - %s of $%.2f successful. New balance: $%s\n",
                         timestamp, account_name, action, amount, new_balance) < 0;
    if (other_account != NULL && !failed) {
        failed = fprintf(log, "%s\n - Account: %s - %s of $%.2f successful. New balance: $%s\n",
                         timestamp, other_account, other_action, amount, other_balance) < 0;
    }
    if (fclose(log) == EOF) failed = 1;
    return failed ? -1 : 0;
}

/* Read the latest entries for the highlighted account from the log file. */
static void display_transaction_history(const char *account_name) {
    int rows, cols;
    getmaxyx(stdscr, rows, cols);
    int x = cols / 2;
    if (x < 32) x = 32;
    int width = cols - x - 1;
    if (width < 10 || rows < 7) return;

    mvaddnstr(1, x, "Transaction History", width);
    int capacity = (rows - 4) / 3;
    if (capacity < 1) return;

    typedef struct {
        char timestamp[128];
        char details[1024];
    } HistoryEntry;
    HistoryEntry *entries = calloc((size_t)capacity, sizeof(*entries));
    if (entries == NULL) {
        mvaddnstr(3, x, "Unable to load history.", width);
        return;
    }

    FILE *log = fopen("transaction_log.txt", "r");
    if (log == NULL) {
        mvaddnstr(3, x, errno == ENOENT ? "No transactions yet." : "Could not read transaction log.", width);
        free(entries);
        return;
    }

    char timestamp[128], line[1024];
    char prefix[MAX + 20];
    snprintf(prefix, sizeof(prefix), " - Account: %s - ", account_name);
    size_t prefix_len = strlen(prefix);
    int count = 0;
    while (fgets(timestamp, sizeof(timestamp), log) != NULL &&
           fgets(line, sizeof(line), log) != NULL) {
        if (strncmp(line, prefix, prefix_len) != 0) continue;
        const char *details = line + prefix_len;
        /* Match known actions so account names that share a prefix don't overlap. */
        if (strncmp(details, "deposit of $", 12) != 0 &&
            strncmp(details, "withdrawal of $", 15) != 0 &&
            strncmp(details, "transfer to ", 12) != 0 &&
            strncmp(details, "transfer from ", 14) != 0) continue;
        int slot = count % capacity;
        timestamp[strcspn(timestamp, "\r\n")] = '\0';
        line[strcspn(line, "\r\n")] = '\0';
        snprintf(entries[slot].timestamp, sizeof(entries[slot].timestamp), "%s", timestamp);
        snprintf(entries[slot].details, sizeof(entries[slot].details), "%s", details);
        count++;
    }
    int read_error = ferror(log);
    fclose(log);

    if (read_error) {
        mvaddnstr(3, x, "Error reading transaction log.", width);
    } else if (count == 0) {
        mvaddnstr(3, x, "No transactions yet.", width);
    } else {
        int shown = count < capacity ? count : capacity;
        for (int i = 0; i < shown; i++) {
            int slot = (count - 1 - i) % capacity;
            int row = 3 + i * 3;
            char *balance = strstr(entries[slot].details, " successful. New balance: $");
            if (balance != NULL) {
                *balance = '\0';
                balance += strlen(" successful. New balance: $");
            }
            mvaddnstr(row, x, entries[slot].timestamp, width);
            mvaddnstr(row + 1, x, entries[slot].details, width);
            if (balance != NULL) {
                char balance_line[BALANCE_SIZE + 20];
                snprintf(balance_line, sizeof(balance_line), "New balance: $%s", balance);
                mvaddnstr(row + 2, x, balance_line, width);
            }
        }
    }
    free(entries);
}

static void free_account_data(Account_data *account) {
    for (int i = 0; i < account->account_count; i++) {
        free(account->accounts[i][0]);
        free(account->accounts[i][1]);
    }
    free(account->accounts);
    free(account->transactions);
}

int main() {

    Account_data account = {0};

    account.account_capacity = MAX_ACCOUNTS;

    account.accounts = calloc(account.account_capacity,
                          sizeof(*account.accounts));

    account.transactions = calloc(account.account_capacity,
                              sizeof(*account.transactions));

    if (account.accounts == NULL || account.transactions == NULL) {
        free_account_data(&account);
        fprintf(stderr, "Could not allocate account data.\n");
        return 1;
    }
    
    *account.username = "admin";
    *account.password = "1234";
    account.accounts[0][0] = strdup("checking");
    account.accounts[1][0] = strdup("savings");
    account.account_count = 2;
    if (account.accounts[0][0] == NULL || account.accounts[1][0] == NULL) {
        free_account_data(&account);
        fprintf(stderr, "Could not allocate account names.\n");
        return 1;
    }
    const char *starting_balances[] = {"1000.00", "2000.00"};
    /* Each balance points to a writable buffer owned by this account. */
    for (int i = 0; i < account.account_count; i++) {
        account.accounts[i][1] = malloc(BALANCE_SIZE);
        if (account.accounts[i][1] == NULL) {
            free_account_data(&account);
            fprintf(stderr, "Could not allocate account balance.\n");
            return 1;
        }
        strcpy(account.accounts[i][1], starting_balances[i]);
    }
    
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
        free_account_data(&account);
        return 1;
    }

    int highlight = 0;
    int ch;
    int running = 1;

    // *********************************************************************

    while (running) {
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
        
        if (highlight == account.account_count) attron(A_REVERSE);
        else attroff(A_REVERSE);
        mvprintw(account.account_count + accounts_offset, 2, "Create New Account");

        if (highlight == account.account_count + 1) attron(A_REVERSE);
        else attroff(A_REVERSE);
        mvprintw(account.account_count + accounts_offset + 1, 2, "Exit");

        attroff(A_REVERSE);
        mvprintw(account.account_count + 6, 2, "Use Up/Down arrows and press Enter.");

        
        if (highlight < account.account_count) {
            display_transaction_history(account.accounts[highlight][0]);
        }
        
        refresh();

        ch = getch();
        switch (ch) {
            case ERR:
                running = 0;
                break;
            case KEY_UP:
                highlight = (highlight - 1 + account.account_count + 2) % (account.account_count + 2);
                break;
            case KEY_DOWN:
                highlight = (highlight + 1) % (account.account_count + 2);
                break;
            case '\n':
            case '\r':
            case KEY_ENTER:
                if (highlight < account.account_count) {
                    account_menu(&account, highlight);
                } else if (highlight == account.account_count) {
                    createNewAccount(&account);
                } else {
                    running = 0;
                }
                break;
        }
    }

    endwin();
    free_account_data(&account);
    return 0;
}
// *****************************************************************************
// Reads a password character-by-character and displays '*' masks
int get_masked_password(WINDOW *win, int y, int x, char *buf, int max_len) {
    int i = 0;
    int ch;
    noecho();
    curs_set(1);

    while (1) {
        ch = wgetch(win);
        if (ch == ERR || ch == '\n' || ch == '\r' || ch == KEY_ENTER) {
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
    return ch == ERR ? ERR : OK;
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
// *****************************************************************************

// Displays the login popup before anything else; returns 1 on success
/* Returns 1 when the user logs in or creates an account, 0 on exit/error. */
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
        if (get_masked_password(win, 5, 13, password, sizeof(password)) == ERR) break;

        if (logged_in_user[0] == '\0' || password[0] == '\0' ||
            strpbrk(logged_in_user, " \t\r\n") || strpbrk(password, " \t\r\n")) {
            mvwprintw(win, 7, 3, "Enter a username and password without spaces.");
            mvwprintw(win, 9, 3, "Press any key to try again.");
            wrefresh(win);
            if (wgetch(win) == ERR) break;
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
            if (wgetch(win) == ERR) break;
            continue;
        }

        mvwprintw(win, 7, 3, "Username not found. Create an account? (y/n): ");
        wrefresh(win);
        int choice = wgetch(win);
        if (choice == ERR) break;
        if (choice != 'y' && choice != 'Y') {
            mvwprintw(win, 9, 3, "Press any key to try again, or q to exit.");
            wrefresh(win);
            choice = wgetch(win);
            if (choice == ERR || choice == 'q' || choice == 'Q') break;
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
    if (max_y < box_h || max_x < box_w) return 0;
    int start_y = (max_y - box_h) / 2;
    int start_x = (max_x - box_w) / 2;

    WINDOW *popup = newwin(box_h, box_w, start_y, start_x);
    if (popup == NULL) return 0;
    box(popup, 0, 0);
    mvwprintw(popup, 1, 2, "%s", label);
    wrefresh(popup);

    echo();
    curs_set(1);

    char input[32] = {0};
    int result = mvwgetnstr(popup, 2, 2, input, sizeof(input) - 1);

    noecho();
    curs_set(0);
    delwin(popup);

    if (result == ERR || !input[0]) return 0;
    const char *rest = input + strspn(input, "0123456789");
    if (*rest == '.') {
        rest++;
        size_t decimals = strspn(rest, "0123456789");
        if (decimals > 2) return 0;
        rest += decimals;
    }
    if (*rest != '\0') return 0;
    return strtod(input, NULL);
}
// *****************************************************************************
int transferMoney(Account_data *account, int currentAccount) {
    if (account == NULL || account->accounts == NULL ||
        currentAccount < 0 || currentAccount >= account->account_count ||
        account->account_count < 2 || account->account_count > account->account_capacity) {
        return -1;
    }
    for (int i = 0; i < account->account_count; i++) {
        if (account->accounts[i][0] == NULL || account->accounts[i][1] == NULL) return -1;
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
        } else if (ch == 27 || ch == ERR) {
            return 0; /* Cancelled */
        } else if (ch == '\n' || ch == '\r' || ch == KEY_ENTER) {
            break;
        }
    }

    clear();
    mvprintw(2, 2, "Transfer to: %s",
             account->accounts[destination][0]);
    refresh();

    double amount = prompt_amount("Enter transfer amount: ");
    if (amount <= 0) {
        mvprintw(6, 2, "Invalid amount. Press any key.");
        refresh();
        getch();
        return -1;
    }

    double sourceBalance = atof(account->accounts[currentAccount][1]);
    double destinationBalance = atof(account->accounts[destination][1]);

    if (amount > sourceBalance) {
        mvprintw(6, 2, "Insufficient funds. Press any key.");
        refresh();
        getch();
        return -1;
    }

    /* Format the two new balances as strings. */
    char newSource[BALANCE_SIZE];
    char newDestination[BALANCE_SIZE];

    int sourceLength = snprintf(newSource, sizeof(newSource), "%.2f",
                                sourceBalance - amount);
    int destinationLength = snprintf(newDestination, sizeof(newDestination),
                                     "%.2f", destinationBalance + amount);

    if (sourceLength < 0 || sourceLength >= (int)sizeof(newSource) ||
        destinationLength < 0 ||
        destinationLength >= (int)sizeof(newDestination)) {
        return -1;
    }

    strcpy(account->accounts[currentAccount][1], newSource);
    strcpy(account->accounts[destination][1], newDestination);

    char source_action[MAX + 20];
    char destination_action[MAX + 20];
    snprintf(source_action, sizeof(source_action), "transfer to %s", account->accounts[destination][0]);
    snprintf(destination_action, sizeof(destination_action), "transfer from %s", account->accounts[currentAccount][0]);
    int log_result = log_transaction(account->accounts[currentAccount][0], source_action,
                                     amount, newSource, account->accounts[destination][0],
                                     destination_action, newDestination);
    if (log_result == 0) {
        mvprintw(6, 2, "Transfer successful. Press any key.");
    } else {
        mvprintw(6, 2, "Transfer successful, but logging failed. Press any key.");
    }
    refresh();
    getch();

    return 1; /* Successful */
}
// *****************************************************************************
void account_menu(Account_data *account, int account_num) {
    if (account == NULL || account->accounts == NULL || account_num < 0 ||
        account_num >= account->account_count || account_num >= account->account_capacity ||
        account->accounts[account_num][0] == NULL || account->accounts[account_num][1] == NULL) {
        return;
    }
    char *balance = account->accounts[account_num][1];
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
        mvprintw(3, 2, "Balance: $%s", balance);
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
            case ERR:
                return;
            case KEY_UP:
                highlight = (highlight - 1 + num_actions) % num_actions;
                break;
            case KEY_DOWN:
                highlight = (highlight + 1) % num_actions;
                break;
            case '\n':
            case '\r':
            case KEY_ENTER:
                if (highlight == 0 || highlight == 1) {
                    int withdrawing = highlight == 1;
                    double amount = prompt_amount(withdrawing ? "Enter withdraw amount: "
                                                               : "Enter deposit amount: ");
                    double current_balance = atof(balance);
                    if (amount <= 0) {
                        snprintf(status_msg, sizeof(status_msg), "Enter a positive dollar amount.");
                    } else if (withdrawing && amount > current_balance) {
                        snprintf(status_msg, sizeof(status_msg), "Insufficient funds.");
                    } else {
                        double updated_balance = withdrawing ? current_balance - amount
                                                             : current_balance + amount;

                        int num_transactions = sizeof(account->transactions[account_num]) /
                            sizeof(account->transactions[account_num][0]);

                        for(int i = 0; i < num_transactions; i+=2){
                            if(account->transactions[account_num][i] == NULL){
                                if(withdrawing){
                                    snprintf(account->transactions[account_num][i], sizeof("withdraw"), "withdraw");
                                } else {
                                    snprintf(account->transactions[account_num][i], sizeof("deposit"), "deposit");
                                }
                                char amount_str[256];
                                snprintf(account->transactions[account_num][i], sizeof(amount_str), "%.2f", amount);
                            }
                        }

                        char new_balance[BALANCE_SIZE];
                        int length = snprintf(new_balance, sizeof(new_balance), "%.2f", updated_balance);
                        if (length < 0 || length >= (int)sizeof(new_balance)) {
                            snprintf(status_msg, sizeof(status_msg), "Balance is too large.");
                        } else {
                            strcpy(balance, new_balance);
                            if (log_transaction(account->accounts[account_num][0],
                                                withdrawing ? "withdrawal" : "deposit",
                                                amount, balance, NULL, NULL, NULL) == 0) {
                                snprintf(status_msg, sizeof(status_msg), "%s $%.2f.",
                                         withdrawing ? "Withdrew" : "Deposited", amount);
                            } else {
                                snprintf(status_msg, sizeof(status_msg),
                                         "Transaction successful, but logging failed.");
                            }
                        }
                    }
                } else if (highlight == 2) {
                    status_msg[0] = '\0';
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

void createNewAccount(Account_data *account) {
    if (account == NULL || account->accounts == NULL || account->transactions == NULL) {
        return;
    }

    char new_account_name[MAX];
    clear();
    echo();
    curs_set(1);
    mvprintw(2, 2, "Enter new account name: ");
    int input_result = getnstr(new_account_name, sizeof(new_account_name) - 1);
    noecho();
    curs_set(0);

    if (input_result == ERR) return;
    if (strlen(new_account_name) == 0) {
        mvprintw(4, 2, "Account name cannot be empty. Press any key.");
        refresh();
        getch();
        return;
    }

    for (int i = 0; i < account->account_count; i++) {
        if (strcmp(account->accounts[i][0], new_account_name) == 0) {
            mvprintw(4, 2, "Account name already exists. Press any key.");
            refresh();
            getch();
            return;
        }
    }

    if (resize_accounts(account) < 0) {
        mvprintw(4, 2, "Failed to create new account. Press any key.");
        refresh();
        getch();
        return;
    }

    int new_index = account->account_count;
    char *name = strdup(new_account_name);
    char *balance = malloc(BALANCE_SIZE);
    if (name == NULL || balance == NULL) {
        free(name);
        free(balance);
        mvprintw(4, 2, "Failed to create new account. Press any key.");
        refresh();
        getch();
        return;
    }
    strcpy(balance, "0.00");
    account->accounts[new_index][0] = name;
    account->accounts[new_index][1] = balance;
    memset(account->transactions[new_index], 0, sizeof(account->transactions[new_index]));
    account->account_count++;

    mvprintw(4, 2, "Account '%s' created successfully. Press any key.", new_account_name);
    refresh();
    getch();
}
