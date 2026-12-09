#ifndef ACCOUNT_DATA_H
#define ACCOUNT_DATA_H

#define MAX 256
#define MAX_ACCOUNTS 10
#define MAX_TRNASACTION_HISTORY 256
#define SERVER_IP "100.126.96.5"
#define SERVER_PORT 1234
#define MAX_USERNAME 32
#define MAX_ACCOUNT_NAME 32
#define MAX_PASSWORD 64
#define HISTORY_ROWS 12

typedef struct {
    char *username[MAX];
    char *password[MAX];
    char *accounts[MAX_ACCOUNTS][2];
    char *transactions[MAX_ACCOUNTS][MAX_TRNASACTION_HISTORY];
    int account_count;
} Account_data;

/* Server functions. Free the strings returned by loadUserFromFile. */
int saveUserToFile(const Account_data *user);
int loadUserFromFile(const char *username, Account_data *user);
void freeLoadedUser(Account_data *user);

#endif
