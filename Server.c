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

#define MAX 256
#define SERVER_PORT 1234
#define MAX_ACCOUNTS 100
#define DEFAULT_BALANCE 1000

typedef struct {
    int accountNumber;
    float balance;
} Account;

/* Accounts and the transaction log are shared by all client threads. */
static Account accounts[MAX_ACCOUNTS];
static int numAccounts = 0;
static pthread_mutex_t accountsMutex = PTHREAD_MUTEX_INITIALIZER;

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

/* Called with accountsMutex held. The fixed array keeps account pointers valid. */
static Account *setAccountNumber(const char *accountnumber)
{
    int number = atoi(accountnumber);
    for (int i = 0; i < numAccounts; i++) {
        if (accounts[i].accountNumber == number) return &accounts[i];
    }
    if (numAccounts == MAX_ACCOUNTS) return NULL;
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
