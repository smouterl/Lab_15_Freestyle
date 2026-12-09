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

    while (1) {
        clear();
        attroff(A_REVERSE);
        mvprintw(0, 2, "User: %s", username_input);
        
        // offset for accounts info
        int accounts_offset = 3;
        for(int i = 0; i < account.account_count; i++) {