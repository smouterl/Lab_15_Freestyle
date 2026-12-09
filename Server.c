/**********************************************
* TCP banking server: one thread per client
***********************************************/
#include <arpa/inet.h>
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>
#include "account_data.h"

#define MAX 256
#define SERVER_PORT 1234
#define LEGACY_MAX_ACCOUNTS 100
#define DEFAULT_BALANCE 1000

typedef struct {
    int accountNumber;
    float balance;
} Account;

/* Accounts and the transaction log are shared by all client threads. */
static Account accounts[LEGACY_MAX_ACCOUNTS];
static int numAccounts = 0;
static pthread_mutex_t accountsMutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t fileMutex = PTHREAD_MUTEX_INITIALIZER;
static int allowUserUpdates = 0;

/* The existing client protocol sends each account, command, and response
   as a zero-padded 256-byte message. TCP may split a message across reads. */
static int receiveMessage(int socketFd, char message[MAX])
{
    size_t total = 0;
    while (total < MAX) {
        ssize_t count = recv(socketFd, message + total, MAX - total, 0);
        if (count == 0) return 0;
        if (count < 0) {
            if (errno == EINTR) continue;
            return -1;
        }
        total += (size_t)count;
    }
    message[MAX - 1] = '\0';
    return 1;
}

static int sendMessage(int socketFd, const char message[MAX])
{
    size_t total = 0;
    while (total < MAX) {
        ssize_t count = send(socketFd, message + total, MAX - total, MSG_NOSIGNAL);
        if (count < 0) {
            if (errno == EINTR) continue;
            return -1;
        }
        if (count == 0) return -1;
        total += (size_t)count;
    }
    return 0;
}

/* Return true when a string can be stored as one CSV field. */
static int validField(const char *field)
{
    return field && field[0] && strlen(field) < MAX && !strpbrk(field, ",\r\n");
}

/* Save one user while keeping the other users already in the text file. */
int saveUserToFile(const Account_data *user)
{
    if (!user || !validField(user->username[0]) || !validField(user->password[0]) ||
        user->account_count < 0 || user->account_count > MAX_ACCOUNTS) return -1;
    for (int i = 0; i < user->account_count; i++) {
        if (!validField(user->accounts[i][0]) || !validField(user->accounts[i][1])) return -1;
        for (int j = 0; j < MAX_TRNASACTION_HISTORY; j++)
            if (user->transactions[i][j] && !validField(user->transactions[i][j])) return -1;
    }

    pthread_mutex_lock(&fileMutex);
    FILE *input = fopen("users.txt", "r");
    if (!input && errno != ENOENT) {
        pthread_mutex_unlock(&fileMutex);
        return -1;
    }
    FILE *output = fopen("users.txt.tmp", "w");
    if (!output) {
        if (input) fclose(input);
        pthread_mutex_unlock(&fileMutex);
        return -1;
    }

    /* Copy all existing users except the one being updated. */
    char line[MAX * 2 + 80];
    int insideUser = 0, skipUser = 0, error = 0;
    if (input) {
        while (fgets(line, sizeof(line), input)) {
            if (!strchr(line, '\n')) { error = 1; break; }
            if (strncmp(line, "USER,", 5) == 0) {
                char *end = strchr(line + 5, ',');
                if (insideUser || !end) { error = 1; break; }
                size_t nameLength = (size_t)(end - (line + 5));
                skipUser = strlen(user->username[0]) == nameLength &&
                           strncmp(line + 5, user->username[0], nameLength) == 0;
                insideUser = 1;
            } else if (!insideUser) {
                error = 1;
                break;
            }
            if (!skipUser && fputs(line, output) == EOF) { error = 1; break; }
            if (strcmp(line, "END\n") == 0) insideUser = 0;
        }
        if (insideUser || ferror(input)) error = 1;
        fclose(input);
    }

    /* Write the current user and each account/transaction as CSV lines. */
    if (!error) {
        fprintf(output, "USER,%s,%s,%d\n", user->username[0], user->password[0], user->account_count);
        for (int i = 0; i < user->account_count; i++) {
            fprintf(output, "ACCOUNT,%d,%s,%s\n", i, user->accounts[i][0], user->accounts[i][1]);
            for (int j = 0; j < MAX_TRNASACTION_HISTORY; j++)
                if (user->transactions[i][j])
                    fprintf(output, "TRANSACTION,%d,%d,%s\n", i, j, user->transactions[i][j]);
        }
        fputs("END\n", output);
        if (ferror(output)) error = 1;
    }
    if (fclose(output) != 0) error = 1;
    if (!error && rename("users.txt.tmp", "users.txt") != 0) error = 1;
    if (error) remove("users.txt.tmp");
    pthread_mutex_unlock(&fileMutex);
    return error ? -1 : 0;
}

/* Only call this for records created by loadUserFromFile or by the server's
   receive function; those records contain allocated copies of their strings. */
void freeLoadedUser(Account_data *user)
{
    free(user->username[0]);
    free(user->password[0]);
    for (int i = 0; i < MAX_ACCOUNTS; i++) {
        free(user->accounts[i][0]);
        free(user->accounts[i][1]);
        for (int j = 0; j < MAX_TRNASACTION_HISTORY; j++) free(user->transactions[i][j]);
    }
    memset(user, 0, sizeof(*user));
}

/* Read the CSV-style lines with fgets and strtok_r, like the lab example.
   user must be empty before the call. Returns 1 when found, 0 if not found. */
int loadUserFromFile(const char *username, Account_data *user)
{
    if (!validField(username) || !user) return -1;
    memset(user, 0, sizeof(*user));
    pthread_mutex_lock(&fileMutex);
    FILE *fp = fopen("users.txt", "r");
    if (!fp) {
        int result = errno == ENOENT ? 0 : -1;
        pthread_mutex_unlock(&fileMutex);
        return result;
    }
    char line[MAX * 2 + 80];
    int found = 0, result = 0;
    while (fgets(line, sizeof(line), fp)) {
        char *save, *type = strtok_r(line, ",\r\n", &save);
        if (!type) { result = -1; break; }
        if (strcmp(type, "USER") == 0) {
            char *name = strtok_r(NULL, ",\r\n", &save);
            char *password = strtok_r(NULL, ",\r\n", &save);
            char *count = strtok_r(NULL, ",\r\n", &save);
            if (!name || !password || !count || found) { result = -1; break; }
            if (strcmp(name, username) != 0) continue;
            char *end;
            long total = strtol(count, &end, 10);
            if (*end || total < 0 || total > MAX_ACCOUNTS) { result = -1; break; }
            user->username[0] = strdup(name);
            user->password[0] = strdup(password);
            user->account_count = (int)total;
            if (!user->username[0] || !user->password[0]) { result = -1; break; }
            found = 1;
        } else if (found && strcmp(type, "ACCOUNT") == 0) {
            char *index = strtok_r(NULL, ",\r\n", &save);
            char *number = strtok_r(NULL, ",\r\n", &save);
            char *balance = strtok_r(NULL, ",\r\n", &save);
            if (!index || !number || !balance) { result = -1; break; }
            char *end;
            long i = strtol(index, &end, 10);
            if (*end || i < 0 || i >= user->account_count || user->accounts[i][0]) { result = -1; break; }
            user->accounts[i][0] = strdup(number);
            user->accounts[i][1] = strdup(balance);
            if (!user->accounts[i][0] || !user->accounts[i][1]) { result = -1; break; }
        } else if (found && strcmp(type, "TRANSACTION") == 0) {
            char *account = strtok_r(NULL, ",\r\n", &save);
            char *index = strtok_r(NULL, ",\r\n", &save);
            char *text = strtok_r(NULL, ",\r\n", &save);
            if (!account || !index || !text) { result = -1; break; }
            char *end1, *end2;
            long i = strtol(account, &end1, 10), j = strtol(index, &end2, 10);
            if (*end1 || *end2 || i < 0 || i >= user->account_count || j < 0 ||
                j >= MAX_TRNASACTION_HISTORY || user->transactions[i][j]) { result = -1; break; }
            user->transactions[i][j] = strdup(text);
            if (!user->transactions[i][j]) { result = -1; break; }
        } else if (found && strcmp(type, "END") == 0) {
            result = 1;
            for (int i = 0; i < user->account_count; i++)
                if (!user->accounts[i][0] || !user->accounts[i][1]) result = -1;
            break;
        }
    }
    if (found && result == 0) result = -1;
    if (ferror(fp)) result = -1;
    fclose(fp);
    pthread_mutex_unlock(&fileMutex);
    if (result < 0) freeLoadedUser(user);
    return result;
}

static int receiveNumber(int client, int max, int *result)
{
    char line[MAX], *end;
    if (receiveMessage(client, line) <= 0 || !line[0]) return -1;
    errno = 0;
    long value = strtol(line, &end, 10);
    if (errno || *end || value < 0 || value > max) return -1;
    *result = (int)value;
    return 0;
}

static int receiveString(int client, char **field)
{
    char message[MAX];
    if (receiveMessage(client, message) <= 0 || !validField(message)) return -1;
    *field = strdup(message);
    return *field ? 0 : -1;
}

/* Read one complete user record sent by updateServer().
   Return -1 on protocol errors; the caller then closes the connection. */
static int receiveAccountUpdate(int client)
{
    Account_data data = {0};
    int result = -1;
    if (receiveString(client, &data.username[0]) < 0 ||
        receiveString(client, &data.password[0]) < 0 ||
        receiveNumber(client, MAX_ACCOUNTS, &data.account_count) < 0) goto done;
    for (int i = 0; i < data.account_count; i++) {
        int count;
        if (receiveString(client, &data.accounts[i][0]) < 0 ||
            receiveString(client, &data.accounts[i][1]) < 0 ||
            receiveNumber(client, MAX_TRNASACTION_HISTORY, &count) < 0) goto done;
        for (int j = 0; j < count; j++) {
            int index;
            if (receiveNumber(client, MAX_TRNASACTION_HISTORY - 1, &index) < 0 ||
                data.transactions[i][index] || receiveString(client, &data.transactions[i][index]) < 0) goto done;
        }
    }
    char response[MAX] = {0};
    if (!allowUserUpdates)
        snprintf(response, sizeof(response), "USER_UPDATE_DISABLED");
    else
        snprintf(response, sizeof(response), "%s", saveUserToFile(&data) == 0 ? "USER_UPDATE_OK" : "USER_UPDATE_FAILED");
    result = sendMessage(client, response);
done:
    freeLoadedUser(&data);
    return result;
}

/* Called with accountsMutex held. The fixed array keeps account pointers valid. */
static Account *setAccountNumber(const char *accountnumber)
{
    int number = atoi(accountnumber);
    for (int i = 0; i < numAccounts; i++) {
        if (accounts[i].accountNumber == number) return &accounts[i];
    }
    if (numAccounts == LEGACY_MAX_ACCOUNTS) return NULL;
    accounts[numAccounts].accountNumber = number;
    accounts[numAccounts].balance = DEFAULT_BALANCE;
    return &accounts[numAccounts++];
}

/* Called with accountsMutex held so log entries match the balance updates. */
static void logTransaction(const Account *account, const char *action, int amount)
{
    time_t now = time(NULL);
    struct tm timeInfo;
    char timestamp[50];
    localtime_r(&now, &timeInfo);
    strftime(timestamp, sizeof(timestamp), "%a %b %e %H:%M:%S %Y", &timeInfo);
    printf("%s\n - Account: %d - %s of $%.2f successful. New balance: $%.2f\n",
           timestamp, account->accountNumber, action, (double)amount, account->balance);
    FILE *file = fopen("transaction_log.txt", "a");
    if (file == NULL) {
        perror("transaction_log.txt");
        return;
    }
    fprintf(file, "%s\n - Account: %d - %s of $%.2f successful. New balance: $%.2f\n",
            timestamp, account->accountNumber, action, (double)amount, account->balance);
    fclose(file);
}

static void *serveClient(void *argument)
{
    int client = *(int *)argument;
    free(argument);
    char message[MAX];
    char response[MAX];

    if (receiveMessage(client, message) <= 0) {
        close(client);
        return NULL;
    }

    pthread_mutex_lock(&accountsMutex);
    Account *account = setAccountNumber(message);
    pthread_mutex_unlock(&accountsMutex);
    if (account == NULL) {
        memset(response, 0, sizeof(response));
        snprintf(response, sizeof(response), "Server Response: Failed to set account number. Maximum accounts reached.\n");
        sendMessage(client, response);
        close(client);
        return NULL;
    }

    while (receiveMessage(client, message) > 0) {
        if (strcmp(message, "saveuser") == 0) {
            if (receiveAccountUpdate(client) < 0) break;
            continue;
        }
        char *save = NULL;
        char *command = strtok_r(message, " ", &save);
        char *amountText = strtok_r(NULL, " ", &save);
        int amount = amountText != NULL ? atoi(amountText) : 0;
        memset(response, 0, sizeof(response));

        if (command == NULL) {
            snprintf(response, sizeof(response), "Server Response: Invalid command\n");
        } else if (amount < 0) {
            snprintf(response, sizeof(response), "Server Response: Invalid amount\n");
        } else if (strcmp(command, "exit") == 0) {
            break; /* Only this client exits; the listening server keeps running. */
        } else {
            /* Hold the lock over the entire transaction, including its log. */
            pthread_mutex_lock(&accountsMutex);
            if (strcmp(command, "withdraw") == 0) {
                if (amount > account->balance) {
                    snprintf(response, sizeof(response), "Server Response: Insufficient funds\n");
                } else {
                    account->balance -= amount;
                    snprintf(response, sizeof(response), "Server Response: Withdrawal of %d successful. New balance: %f\n", amount, account->balance);
                    logTransaction(account, command, amount);
                }
            } else if (strcmp(command, "deposit") == 0) {
                account->balance += amount;
                snprintf(response, sizeof(response), "Server Response: Deposit of %d successful. New balance: %f\n", amount, account->balance);
                logTransaction(account, command, amount);
            } else if (strcmp(command, "balance") == 0) {
                snprintf(response, sizeof(response), "Server Response: Your balance is: %f\n", account->balance);
            } else {
                snprintf(response, sizeof(response), "Server Response: Invalid command\n");
            }
            pthread_mutex_unlock(&accountsMutex);
        }
        if (sendMessage(client, response) < 0) break;
    }

    close(client);
    printf("Client disconnected\n");
    return NULL;
}

int main(void)
{
    const char *updates = getenv("LAB15_ALLOW_UNAUTHENTICATED_UPDATES");
    allowUserUpdates = updates && strcmp(updates, "1") == 0;
    int listener = socket(AF_INET, SOCK_STREAM, 0);
    if (listener < 0) { perror("socket"); return 1; }
    int reuse = 1;
    setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
    struct sockaddr_in address = {0};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    address.sin_port = htons(SERVER_PORT);
    if (bind(listener, (struct sockaddr *)&address, sizeof(address)) < 0 ||
        listen(listener, 5) < 0) {
        perror("server setup");
        close(listener);
        return 1;
    }
    printf("Server listening on port %d\n", SERVER_PORT);

    for (;;) {
        struct sockaddr_in clientAddress;
        socklen_t addressLength = sizeof(clientAddress);
        int client = accept(listener, (struct sockaddr *)&clientAddress, &addressLength);
        if (client < 0) {
            if (errno != EINTR) perror("accept");
            continue;
        }
        int *clientArgument = malloc(sizeof(*clientArgument));
        if (clientArgument == NULL) {
            perror("malloc");
            close(client);
            continue;
        }
        *clientArgument = client;
        pthread_t thread;
        int result = pthread_create(&thread, NULL, serveClient, clientArgument);
        if (result != 0) {
            fprintf(stderr, "pthread_create: %s\n", strerror(result));
            free(clientArgument);
            close(client);
            continue;
        }
        pthread_detach(thread);
        printf("Client connected: %s:%d\n", inet_ntoa(clientAddress.sin_addr), ntohs(clientAddress.sin_port));
    }
}
