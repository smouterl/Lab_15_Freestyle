#ifndef ACCOUNT_DATA_H
#define ACCOUNT_DATA_H

#define MAX 256
#define MAX_ACCOUNTS 10
#define MAX_TRNASACTION_HISTORY 256

typedef struct {
    char *username[MAX];
    char *password[MAX];
    char *accounts[MAX_ACCOUNTS][2];
    char *transactions[MAX_ACCOUNTS][MAX_TRNASACTION_HISTORY];
    int account_count;
} Account_data;

/* Client functions. Strings remain owned by the caller. */
int updateLocalBalance(Account_data *user, int account, char *newBalance);
int updateServer(int socketFd, const Account_data *user);

/* Server functions. Free the strings returned by loadUserFromFile. */
int saveUserToFile(const Account_data *user);
int loadUserFromFile(const char *username, Account_data *user);
void freeLoadedUser(Account_data *user);

#endif
