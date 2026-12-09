/**********************************************
* TCP banking server: one thread per client
***********************************************/
#include <arpa/inet.h>
#include <ctype.h>
#include <crypt.h>
#include <errno.h>
#include <limits.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>
#include "account_data.h"

/* Hold this across each load, edit, and save so clients never overwrite
   one another's account changes. */
static pthread_mutex_t accountsMutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t fileMutex = PTHREAD_MUTEX_INITIALIZER;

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
    char temporary[] = "users.txt.tmp.XXXXXX";
    int fd = mkstemp(temporary);
    FILE *output = fd < 0 ? NULL : fdopen(fd, "w");
    if (!output) {
        if (fd >= 0) {
            close(fd);
            unlink(temporary);
        }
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
    if (!error && (fflush(output) != 0 || fsync(fd) != 0)) error = 1;
    if (fclose(output) != 0) error = 1;
    if (!error && rename(temporary, "users.txt") != 0) error = 1;
    if (error) unlink(temporary);
    pthread_mutex_unlock(&fileMutex);
    return error ? -1 : 0;
}

/* Server records own their strings. */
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

typedef struct {
    char status[MAX];
    int count;
    char rows[HISTORY_ROWS][MAX];
} Reply;

static int validUsername(const char *name)
{
    return name && name[0] && strlen(name) <= MAX_USERNAME &&
           strspn(name, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-") == strlen(name);
}

static int validAccountName(const char *name)
{
    if (!name || !name[0] || strlen(name) > MAX_ACCOUNT_NAME || name[0] == ' ' ||
        name[strlen(name) - 1] == ' ') return 0;
    for (size_t i = 0; name[i]; i++) {
        if (name[i] < ' ' || name[i] > '~' || name[i] == ',') return 0;
    }
    return 1;
}

/* The file uses integer cents. The client enters amounts like 12 or 12.34. */
static int readCents(const char *text, long long *cents)
{
    if (!text || !text[0] || strspn(text, "0123456789") != strlen(text)) return -1;
    errno = 0;
    *cents = strtoll(text, NULL, 10);
    return errno ? -1 : 0;
}

static int readAmount(const char *text, long long *amount)
{
    if (!text || !isdigit((unsigned char)text[0])) return -1;
    size_t digits = strspn(text, "0123456789");
    const char *fraction = text + digits;
    int cents = 0;
    if (*fraction == '.') {
        fraction++;
        size_t length = strlen(fraction);
        if (length < 1 || length > 2 || strspn(fraction, "0123456789") != length) return -1;
        cents = (fraction[0] - '0') * 10;
        if (length == 2) cents += fraction[1] - '0';
    } else if (*fraction) {
        return -1;
    }

    errno = 0;
    long long dollars = strtoll(text, NULL, 10);
    if (errno || dollars > (LLONG_MAX - cents) / 100) return -1;
    *amount = dollars * 100 + cents;
    return *amount > 0 ? 0 : -1;
}

static void formatMoney(char text[32], long long cents)
{
    snprintf(text, 32, "$%lld.%02lld", cents / 100, cents % 100);
}

/* Account IDs are the one-based positions in a user's file record. */
static int readAccountId(const char *text, const Account_data *user)
{
    long long id;
    if (readCents(text, &id) < 0 || id < 1 || id > user->account_count) return -1;
    return (int)id - 1;
}

static int addAccount(Account_data *user, const char *name)
{
    int index = user->account_count;
    char *accountName = strdup(name);
    char *balance = strdup("0");
    if (!accountName || !balance) {
        free(accountName);
        free(balance);
        return -1;
    }
    user->accounts[index][0] = accountName;
    user->accounts[index][1] = balance;
    user->account_count++;
    return 0;
}

static void authenticate(const char *command, const char *name, const char *password,
                         char session[MAX_USERNAME + 1], Reply *reply)
{
    if (!validUsername(name) || !password || !password[0] ||
        strlen(password) > MAX_PASSWORD || strpbrk(password, "\r\n")) {
        strcpy(reply->status, "ERR Enter a valid username and password.");
        return;
    }

    int registering = strcmp(command, "REGISTER") == 0;
    struct crypt_data cryptState = {0};
    char *hash = NULL;
    if (registering) {
        char salt[CRYPT_GENSALT_OUTPUT_SIZE];
        if (crypt_gensalt_rn("$y$", 0, NULL, 0, salt, sizeof(salt)))
            hash = crypt_r(password, salt, &cryptState);
        if (!hash || hash[0] != '$') {
            strcpy(reply->status, "ERR Could not hash password.");
            return;
        }
    }

    Account_data user = {0};
    pthread_mutex_lock(&accountsMutex);
    int result = loadUserFromFile(name, &user);
    if (result < 0) {
        strcpy(reply->status, "ERR Could not read user records.");
    } else if (registering && result == 1) {
        strcpy(reply->status, "ERR That username already exists.");
    } else if (registering) {
        user.username[0] = strdup(name);
        user.password[0] = strdup(hash);
        if (!user.username[0] || !user.password[0] ||
            addAccount(&user, "checking") < 0 || addAccount(&user, "savings") < 0 ||
            saveUserToFile(&user) < 0) {
            strcpy(reply->status, "ERR Could not save the new user.");
        } else {
            strcpy(session, name);
            strcpy(reply->status, "OK User created.");
        }
    }
    pthread_mutex_unlock(&accountsMutex);

    if (!registering && result >= 0) {
        hash = result == 1 && user.password[0][0] == '$'
             ? crypt_r(password, user.password[0], &cryptState) : NULL;
        if (hash && strcmp(hash, user.password[0]) == 0) {
            strcpy(session, name);
            strcpy(reply->status, "OK Signed in.");
        } else {
            strcpy(reply->status, "ERR Incorrect username or password.");
        }
    }
    freeLoadedUser(&user);
}

static int setBalance(Account_data *user, int account, long long amount)
{
    char text[32];
    snprintf(text, sizeof(text), "%lld", amount);
    char *copy = strdup(text);
    if (!copy) return -1;
    free(user->accounts[account][1]);
    user->accounts[account][1] = copy;
    return 0;
}

static int appendHistory(Account_data *user, int account, const char *action,
                         long long amount, long long balance)
{
    time_t now = time(NULL);
    struct tm local;
    char timeText[32], amountText[32], balanceText[32], entry[MAX];
    if (!localtime_r(&now, &local) ||
        !strftime(timeText, sizeof(timeText), "%Y-%m-%d %H:%M", &local)) return -1;
    formatMoney(amountText, amount);
    formatMoney(balanceText, balance);
    snprintf(entry, sizeof(entry), "%s | %s %s | Balance %s", timeText, action, amountText, balanceText);
    char *copy = strdup(entry);
    if (!copy) return -1;

    char **history = user->transactions[account];
    int index = 0;
    for (int i = 0; i < MAX_TRNASACTION_HISTORY; i++) {
        if (history[i]) history[index++] = history[i];
    }
    for (int i = index; i < MAX_TRNASACTION_HISTORY; i++) history[i] = NULL;
    if (index == MAX_TRNASACTION_HISTORY) {
        free(history[0]);
        index--;
        memmove(history, history + 1, index * sizeof(*history));
    }
    history[index] = copy;
    return 0;
}

static void applyTransaction(Account_data *user, const char *command, int source,
                             int destination, const char *amountText, Reply *reply)
{
    long long amount, balance, destinationBalance = 0;
    int depositing = strcmp(command, "DEPOSIT") == 0;
    if (readAmount(amountText, &amount) < 0) {
        strcpy(reply->status, "ERR Enter a positive amount with up to two decimal places.");
        return;
    }
    if (readCents(user->accounts[source][1], &balance) < 0 ||
        (destination >= 0 && readCents(user->accounts[destination][1], &destinationBalance) < 0)) {
        strcpy(reply->status, "ERR Invalid saved balance.");
        return;
    }
    if (!depositing && amount > balance) {
        strcpy(reply->status, "ERR Insufficient funds.");
        return;
    }
    if ((depositing && amount > LLONG_MAX - balance) ||
        (destination >= 0 && amount > LLONG_MAX - destinationBalance)) {
        strcpy(reply->status, "ERR Balance limit exceeded.");
        return;
    }

    balance = depositing ? balance + amount : balance - amount;
    const char *action = depositing ? "Deposit" : (destination >= 0 ? "Transfer out" : "Withdrawal");
    /* These edits are made on a disposable record. The file only changes
       once we can save both balances and both history entries together. */
    if (setBalance(user, source, balance) < 0 ||
        appendHistory(user, source, action, amount, balance) < 0 ||
        (destination >= 0 &&
         (setBalance(user, destination, destinationBalance + amount) < 0 ||
          appendHistory(user, destination, "Transfer in", amount, destinationBalance + amount) < 0)) ||
        saveUserToFile(user) < 0) {
        strcpy(reply->status, "ERR Could not save transaction.");
        return;
    }
    char money[32];
    formatMoney(money, balance);
    snprintf(reply->status, MAX, "OK %s", money);
}

static void handleBankRequest(Account_data *user, const char *command, char *args, Reply *reply)
{
    if (strcmp(command, "LIST") == 0) {
        for (int i = 0; i < user->account_count; i++) {
            long long balance;
            if (readCents(user->accounts[i][1], &balance) < 0) {
                strcpy(reply->status, "ERR Invalid saved balance.");
                return;
            }
            char money[32];
            formatMoney(money, balance);
            snprintf(reply->rows[i], MAX, "%.200s : %s", user->accounts[i][0], money);
        }
        reply->count = user->account_count;
        snprintf(reply->status, MAX, "OK %d", reply->count);
        return;
    }
    if (strcmp(command, "CREATE") == 0) {
        if (!validAccountName(args)) {
            strcpy(reply->status, "ERR Enter a name of up to 32 characters without commas.");
            return;
        }
        for (int i = 0; i < user->account_count; i++) {
            if (strcmp(user->accounts[i][0], args) == 0) {
                strcpy(reply->status, "ERR That account name already exists.");
                return;
            }
        }
        if (user->account_count >= MAX_ACCOUNTS)
            strcpy(reply->status, "ERR Account limit reached.");
        else if (addAccount(user, args) < 0 || saveUserToFile(user) < 0)
            strcpy(reply->status, "ERR Could not save the account.");
        else
            strcpy(reply->status, "OK Account created.");
        return;
    }

    char *save = NULL;
    int source = readAccountId(strtok_r(args, " ", &save), user);
    if (source < 0) {
        strcpy(reply->status, "ERR Account not found.");
        return;
    }
    if (strcmp(command, "BALANCE") == 0) {
        long long balance;
        if (readCents(user->accounts[source][1], &balance) == 0) {
            char money[32];
            formatMoney(money, balance);
            snprintf(reply->status, MAX, "OK %s", money);
        } else {
            strcpy(reply->status, "ERR Invalid saved balance.");
        }
    } else if (strcmp(command, "HISTORY") == 0) {
        for (int i = MAX_TRNASACTION_HISTORY - 1; i >= 0 && reply->count < HISTORY_ROWS; i--) {
            const char *entry = user->transactions[source][i];
            if (entry) snprintf(reply->rows[reply->count++], MAX, "%s", entry);
        }
        snprintf(reply->status, MAX, "OK %d", reply->count);
    } else if (strcmp(command, "TRANSFER") == 0 || strcmp(command, "DEPOSIT") == 0 ||
               strcmp(command, "WITHDRAW") == 0) {
        int destination = -1;
        if (strcmp(command, "TRANSFER") == 0) {
            destination = readAccountId(strtok_r(NULL, " ", &save), user);
            if (destination < 0 || destination == source) {
                strcpy(reply->status, "ERR Choose a different account.");
                return;
            }
        }
        char *amount = strtok_r(NULL, " ", &save);
        if (strtok_r(NULL, " ", &save)) {
            strcpy(reply->status, "ERR Invalid transaction request.");
            return;
        }
        applyTransaction(user, command, source, destination, amount, reply);
    } else {
        strcpy(reply->status, "ERR Invalid command.");
    }
}

static void *serveClient(void *argument)
{
    int client = *(int *)argument;
    free(argument);
    char session[MAX_USERNAME + 1] = {0};
    char message[MAX];

    while (receiveMessage(client, message) > 0) {
        char *args = NULL;
        char *command = strtok_r(message, " ", &args);
        Reply reply = {0};
        if (!command) {
            strcpy(reply.status, "ERR Invalid command.");
        } else if (strcmp(command, "EXIT") == 0) {
            break;
        } else if (strcmp(command, "LOGIN") == 0 || strcmp(command, "REGISTER") == 0) {
            session[0] = '\0';
            char *password = NULL;
            char *name = strtok_r(args, " ", &password);
            authenticate(command, name, password, session, &reply);
            explicit_bzero(message, sizeof(message));
        } else if (!session[0]) {
            strcpy(reply.status, "ERR Sign in first.");
        } else {
            Account_data user = {0};
            pthread_mutex_lock(&accountsMutex);
            if (loadUserFromFile(session, &user) == 1)
                handleBankRequest(&user, command, args, &reply);
            else
                strcpy(reply.status, "ERR Could not load your accounts.");
            pthread_mutex_unlock(&accountsMutex);
            freeLoadedUser(&user);
        }
        /* Do not hold the account mutex while waiting on a network client. */
        if (sendMessage(client, reply.status) < 0) break;
        for (int i = 0; i < reply.count; i++) {
            if (sendMessage(client, reply.rows[i]) < 0) goto disconnected;
        }
    }
disconnected:
    close(client);
    return NULL;
}


int main(int argc, char **argv)
{
    const char *ip = argc > 1 ? argv[1] : "127.0.0.1";
    long long port = SERVER_PORT;
    struct sockaddr_in address = {0};
    if (argc > 3 || inet_pton(AF_INET, ip, &address.sin_addr) != 1 ||
        (argc == 3 && (readCents(argv[2], &port) < 0 || port > 65535))) {
        fprintf(stderr, "Usage: %s [bind-ipv4 [port]]\n", argv[0]);
        return 1;
    }
    int listener = socket(AF_INET, SOCK_STREAM, 0);
    if (listener < 0) { perror("socket"); return 1; }
    int reuse = 1;
    setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
    address.sin_family = AF_INET;
    address.sin_port = htons((unsigned short)port);
    if (bind(listener, (struct sockaddr *)&address, sizeof(address)) < 0 ||
        listen(listener, 5) < 0) {
        perror("server setup");
        close(listener);
        return 1;
    }
    socklen_t addressLength = sizeof(address);
    if (getsockname(listener, (struct sockaddr *)&address, &addressLength) < 0) {
        perror("getsockname");
        close(listener);
        return 1;
    }
    printf("Server listening on %s:%u\n", ip, (unsigned)ntohs(address.sin_port));
    fflush(stdout);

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
