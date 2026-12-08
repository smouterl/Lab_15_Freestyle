/**********************************************
*  Filename: TCP Server.c
*  Description: Basic TCP comms
*  Author: Bob Turney
*  Date: 3/7/2024
*  Note: gcc -o Server Server.c
*        ./Client
*        ./Server
***********************************************/  
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <netdb.h>
#include <netinet/ip.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <time.h>
// define some constants 
#define MAX 256
#define SERVER_HOST "localhost"
#define SERVER_IP "127.0.0.1" //"127.0.0.1" $hostname -I
#define BUFLEN 256
#define SERVER_PORT 1234
#define MAX_ACCOUNTS 100
#define DEFAULT_BALANCE 1000

char line[BUFLEN];
struct sockaddr_in server_addr, client_addr;
int mysock, csock, r, len, n;
int accountNumber = 0;

typedef struct {
    int accountNumber;
    float balance;
} Account;

int server_init();
int getBalance(Account *account);
int withdraw(double amount, Account *account);
int deposit(double amount, Account *account);
Account* setAccountNumber(char *accountnumber);
void print(double balance, char *bank, double number);

Account accounts[MAX_ACCOUNTS];
int numAccounts = 0;

int main (void)
{
  char line[MAX];
  int k;
  char accountnumber[MAX] = {0};
  int n, number;

  char *bank;
  server_init();
  while (1) //Try to accept a client request
  {
    printf("server: accepting new connection ...\n");
    len = sizeof(client_addr);
    csock = accept(mysock, (struct sockaddr *)&client_addr, &len);
    if (csock < 0)
    {
      printf("server accept error \n");
    }
    printf("server accepted a client connection from \n");
    //printf("Client: IP= %s port=%d", inet_ntoa(client_addr.sin_addr.s_addr), ntohs(client_addr.sin_port));
    printf("Client: IP= %s port=%d \n", inet_ntoa(client_addr.sin_addr), ntohs(client_addr.sin_port));
  
    k = read(csock, accountnumber, MAX);
    Account *currentAccount = setAccountNumber(accountnumber);
    if (currentAccount == NULL) {
        char response[MAX] = {0};
        snprintf(response, MAX, "Server Response: Failed to set account number. Maximum accounts reached.\n");
        n = write(csock, response, MAX);
        close(csock);
        continue; // Skip to the next iteration of the loop
    }
  while(1)
  {
    //n = read(csock, line, MAX);
    n = recvfrom(csock, line, MAX, 0, NULL, NULL);
    if (n == 0)
    {
      printf("server client died, server loops\n");
      close(csock);
      break;
    }

    char *temp2 = strtok(line, " ");
    if (temp2 != NULL) {
        bank = temp2;
    } else {
        printf("Server Response: Invalid command\n");
        char response[MAX] = {0};
        snprintf(response, MAX, "Server Response: Invalid command\n");
        n = write(csock, response, MAX);
        continue; // Skip to the next iteration of the loop
    }
       
  

    char *temp = strtok(NULL, " ");
    if (temp != NULL) {
        number = atoi(temp);
    } else {
        number = 0; // Default value if no number is provided
    }

    if (number < 0) {
        char response[MAX] = {0};
        snprintf(response, MAX, "Server Response: Invalid amount\n");
        n = write(csock, response, MAX);
        continue; // Skip to the next iteration of the loop
    }
   
    char response[MAX] = {0};

if (strcmp(bank, "withdraw") == 0) {
  if (withdraw(number, currentAccount) == -1) { // Assuming the first account is the one to withdraw from
     snprintf(response, MAX, "Server Response: Insufficient funds\n");
  } else {
       snprintf(response, MAX, "Server Response: Withdrawal of %d successful. New balance: %f\n", number, currentAccount->balance);
        print(currentAccount -> balance, bank, number);
    }
} else if (strcmp(bank, "deposit") == 0) {
    if (deposit(number, currentAccount) == 0) { // Assuming the first account is the one to deposit into
        snprintf(response, MAX, "Server Response: Deposit of %d successful. New balance: %f\n", number, currentAccount->balance);
         print(currentAccount -> balance, bank, number);
    } else {
        snprintf(response, MAX, "Server Response: Deposit failed\n");
    }
} else if (strcmp(bank, "balance") == 0) {
    snprintf(response, MAX, "Server Response: Your balance is: %f\n", currentAccount->balance); // Assuming the first account is the one to check balance for
} else if (strcmp(bank, "exit") == 0) {
    snprintf(response, MAX, "Server Response: Exiting...\n");
    close(csock);
    close(mysock);
    return 0;
} else {
    snprintf(response, MAX, "Server Response: Invalid command\n");
}

n = write(csock, response, MAX);
  }
  }
  return 0;
}

int server_init()
{
  printf("create stream socket\n");
  mysock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
  if (mysock < 0)
  {
    printf("socket call failed\n");
    return -1;
  }
  printf("fill server address with host IP and Port number\n");
  server_addr.sin_family = AF_INET;
  server_addr.sin_addr.s_addr = htonl(INADDR_ANY);
  server_addr.sin_port = htons(SERVER_PORT);
  printf("bind the socket");
  r = bind(mysock, (struct sockaddr*)&server_addr, sizeof(server_addr));
  if (r<0)
  {
    printf("bind failed\n");
    return -1;
  }
  printf("server is listening  ...\n");
  listen(mysock, 5); // queue length of 5
  printf("server init done\n");
  return 0;
}

int getBalance(Account *currentAccount) {
     return currentAccount->balance; // Assuming the first account is the one to check balance for
 }

 int withdraw(double amount, Account *currentAccount) {
     if (currentAccount == NULL || amount > currentAccount->balance) {
         return -1;
     }
     currentAccount->balance -= amount;
     return 0;
 }

 int deposit(double amount, Account *currentAccount) {
    currentAccount->balance += amount;
     return 0;
 }
 Account* setAccountNumber(char *accountnumber) {
  accountNumber = atoi(accountnumber);
  // Check if the account already exists
  for (int i = 0; i < numAccounts; i++) {
        if (accounts[i].accountNumber == accountNumber) {
          return &accounts[i]; // Return pointer to the existing account
        }
    }
    // If the account doesn't exist, create a new one
    if (numAccounts < MAX_ACCOUNTS) {
        accounts[numAccounts].accountNumber = accountNumber;
        accounts[numAccounts].balance = DEFAULT_BALANCE; // Initialize with default balance
        Account *currentAccount = &accounts[numAccounts];
        numAccounts++;
        return currentAccount; // Return pointer to the new account
    } else {
        printf("Maximum number of accounts reached.\n");
        return NULL; // Indicate failure to create a new account
    }
 }

void print(double balance, char *bank, double number) {
    // Print out the date and time
    time_t now = time(NULL);
    struct tm *t = localtime(&now);
    char timestamp[50];
    strftime(timestamp, sizeof(timestamp), "%a %b %e %H:%M:%S %Y", t);
    printf("%s\n", timestamp);
    // Print out account number, transaction type, amount, and new balance
    printf("- Account: %d - %s of $%.2f successful. New balance: $%.2f\n", accountNumber, bank, number, balance);
    FILE *fp;
    fp = fopen("transaction_log.txt", "a");

    if (fp == NULL) {
        printf("Error opening file!\n");
        return;
    }
    fprintf(fp, "%s\n - Account: %d - %s of $%.2f successful. New balance: $%.2f\n", timestamp, accountNumber, bank, number, balance);
    fclose(fp);
}