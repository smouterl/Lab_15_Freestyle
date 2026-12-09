/**********************************************
*  Filename: TCP Client.c
*  Description: Basic TCP comms
*  Author: Bob Turney
*  Date: 3/7/2024
*  Note: gcc -o Client Client.c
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
#include <ncurses.h>
#include <errno.h>
#include <limits.h>
#include <ctype.h>
#include "account_data.h"

// define some constants 
#define MAX 256
#define SERVER_HOST "localhost"
#define SERVER_IP "127.0.0.1" //"127.0.0.1" $hostname -I
#define BUFLEN 256
#define SERVER_PORT 1234

char line[BUFLEN];
struct sockaddr_in server_addr;
int sock, r;

int client_init();

/* Send or receive a whole fixed-size message, even if TCP splits it up. */
static int send_message(int fd, const char message[MAX]) {
  size_t total = 0;
  while (total < MAX) {
    ssize_t n = send(fd, message + total, MAX - total, MSG_NOSIGNAL);
    if (n < 0 && errno == EINTR) continue;
    if (n <= 0) return -1;
    total += (size_t)n;
  }
  return 0;
}

static int receive_message(int fd, char message[MAX]) {
  size_t total = 0;
  while (total < MAX) {
    ssize_t n = recv(fd, message + total, MAX - total, 0);
    if (n < 0 && errno == EINTR) continue;
    if (n <= 0) return -1;
    total += (size_t)n;
  }
  message[MAX - 1] = '\0';
  return 0;
}

/* Change the balance in the client's copy. The new string must stay valid
   until the client is finished using it (for example, a string literal or
   a buffer that belongs to the account screen). */
int updateLocalBalance(Account_data *user, int account, char *newBalance) {
  if (!user || account < 0 || account >= user->account_count || !newBalance)
    return -1;
  user->accounts[account][1] = newBalance;
  return 0;
}

/* Each field is sent as one of the 256-byte messages used by this client. */
static int sendField(int fd, const char *field) {
  char message[MAX] = {0};
  if (!field || strlen(field) >= MAX || strpbrk(field, ",\r\n")) return -1;
  strcpy(message, field);
  return send_message(fd, message);
}

static int sendNumber(int fd, int number) {
  char message[MAX] = {0};
  snprintf(message, sizeof(message), "%d", number);
  return send_message(fd, message);
}

/* Send the client's copy to the server after the normal account handshake.
   The server replies once it has saved the user's record. */
int updateServer(int fd, const Account_data *user) {
  if (!user || !user->username[0] || !user->username[0][0] ||
      !user->password[0] || !user->password[0][0] ||
      user->account_count < 0 || user->account_count > MAX_ACCOUNTS) return -1;

  /* Check all fields before sending so an invalid field cannot leave an
     unfinished request on the socket. Commas are reserved for the file. */
  const char *fields[2] = {user->username[0], user->password[0]};
  for (int i = 0; i < 2; i++)
    if (strlen(fields[i]) >= MAX || strpbrk(fields[i], ",\r\n")) return -1;
  for (int i = 0; i < user->account_count; i++) {
    for (int j = 0; j < 2; j++)
      if (!user->accounts[i][j] || !user->accounts[i][j][0] ||
          strlen(user->accounts[i][j]) >= MAX || strpbrk(user->accounts[i][j], ",\r\n")) return -1;
    for (int j = 0; j < MAX_TRNASACTION_HISTORY; j++)
      if (user->transactions[i][j] && (!user->transactions[i][j][0] ||
          strlen(user->transactions[i][j]) >= MAX || strpbrk(user->transactions[i][j], ",\r\n"))) return -1;
  }

  if (sendField(fd, "saveuser") < 0 || sendField(fd, user->username[0]) < 0 ||
      sendField(fd, user->password[0]) < 0 || sendNumber(fd, user->account_count) < 0) return -1;
  for (int i = 0; i < user->account_count; i++) {
    int count = 0;
    for (int j = 0; j < MAX_TRNASACTION_HISTORY; j++)
      if (user->transactions[i][j]) count++;
    if (sendField(fd, user->accounts[i][0]) < 0 || sendField(fd, user->accounts[i][1]) < 0 ||
        sendNumber(fd, count) < 0) return -1;
    for (int j = 0; j < MAX_TRNASACTION_HISTORY; j++)
      if (user->transactions[i][j] &&
          (sendNumber(fd, j) < 0 || sendField(fd, user->transactions[i][j]) < 0)) return -1;
  }
  char response[MAX];
  if (receive_message(fd, response) < 0 || strcmp(response, "USER_UPDATE_OK") != 0) return -1;
  return 0;
}



/* Send one banking command and display the server's answer in the menu. */
static int bankRequest(const char *command, char response[MAX]) {
  char message[MAX] = {0};
  snprintf(message, sizeof(message), "%s", command);
  if (send_message(sock, message) < 0 || receive_message(sock, response) < 0)
    return -1;
  response[strcspn(response, "\r\n")] = '\0';
  return 0;
}

/* The server puts the current balance after a colon in its balance and
   successful transaction responses. */
static int readBalance(const char *response, double *balance) {
  const char *value = strrchr(response, ':');
  char *end;
  if (!value) return -1;
  double result = strtod(value + 1, &end);
  if (end == value + 1) return -1;
  *balance = result;
  return 0;
}

static int checkBalance(double *balance, char response[MAX]) {
  if (bankRequest("balance", response) < 0) return -1;
  return readBalance(response, balance);
}

/* The current server accepts whole dollar amounts. */
static int promptAmount(const char *label, int *amount) {
  char input[32] = {0};
  char *end;
  clear();
  mvprintw(2, 2, "%s (whole dollars): ", label);
  echo();
  curs_set(1);
  int result = getnstr(input, sizeof(input) - 1);
  noecho();
  curs_set(0);
  if (result == ERR || !input[0]) return -1;
  for (size_t i = 0; input[i]; i++)
    if (!isdigit((unsigned char)input[i])) return -1;
  errno = 0;
  long value = strtol(input, &end, 10);
  if (errno || *end || value <= 0 || value > INT_MAX) return -1;
  *amount = (int)value;
  return 0;
}

/* This menu follows the Deposit / Withdraw / Check Balance / Exit menu
   in stuff.c, but asks the server to perform each operation. */
static int accountMenu(const char *accountNumber) {
  const char *actions[] = {"Deposit", "Withdraw", "Check Balance", "Exit"};
  const int actionCount = 4;
  int highlight = 0;
  double balance = 0;
  char response[MAX] = {0};
  char status[MAX] = {0};
  if (checkBalance(&balance, response) < 0) return -1;

  while (1) {
    clear();
    mvprintw(1, 2, "Account %s", accountNumber);
    mvprintw(3, 2, "Balance: $%.2f", balance);
    mvprintw(5, 2, "Select an action:");
    for (int i = 0; i < actionCount; i++) {
      if (i == highlight) attron(A_REVERSE);
      mvprintw(7 + i, 4, " %s ", actions[i]);
      if (i == highlight) attroff(A_REVERSE);
    }
    mvaddnstr(12, 2, status, getmaxx(stdscr) > 3 ? getmaxx(stdscr) - 3 : 0);
    mvprintw(14, 2, "Use Up/Down arrows and press Enter.");
    refresh();

    int ch = getch();
    if (ch == KEY_UP) highlight = (highlight - 1 + actionCount) % actionCount;
    else if (ch == KEY_DOWN) highlight = (highlight + 1) % actionCount;
    else if (ch == '\n' || ch == '\r' || ch == KEY_ENTER) {
      if (highlight == 3) return 0;
      if (highlight == 2) {
        if (checkBalance(&balance, response) < 0) return -1;
      } else {
        int amount;
        if (promptAmount(highlight == 0 ? "Enter deposit amount" : "Enter withdrawal amount", &amount) < 0) {
          snprintf(status, sizeof(status), "Enter a positive whole number.");
          continue;
        }
        char command[MAX];
        snprintf(command, sizeof(command), "%s %d", highlight == 0 ? "deposit" : "withdraw", amount);
        if (bankRequest(command, response) < 0) return -1;
        if (strstr(response, "successful")) readBalance(response, &balance);
      }
      snprintf(status, sizeof(status), "%s", response);
    }
  }
}

/* The existing server selects one account per connection. */
static int accountList(const char *accountNumber) {
  int highlight = 0;
  double balance;
  char response[MAX];
  if (checkBalance(&balance, response) < 0) return -1;
  while (1) {
    clear();
    mvprintw(0, 2, "Accounts");
    if (highlight == 0) attron(A_REVERSE);
    mvprintw(3, 2, "Account %s : $%.2f", accountNumber, balance);
    attroff(A_REVERSE);
    if (highlight == 1) attron(A_REVERSE);
    mvprintw(4, 2, "Exit");
    attroff(A_REVERSE);
    mvprintw(7, 2, "Use Up/Down arrows and press Enter.");
    refresh();

    int ch = getch();
    if (ch == KEY_UP || ch == KEY_DOWN) highlight = 1 - highlight;
    else if (ch == '\n' || ch == '\r' || ch == KEY_ENTER) {
      if (highlight == 1) return 0;
      if (accountMenu(accountNumber) < 0 || checkBalance(&balance, response) < 0) return -1;
    }
  }
}

int main(void) {
  char accountNumber[MAX] = {0};
  if (client_init() < 0) return 1;

  initscr();
  cbreak();
  noecho();
  keypad(stdscr, TRUE);
  curs_set(0);
  mvprintw(2, 2, "Enter account number: ");
  echo();
  curs_set(1);
  int input = getnstr(accountNumber, sizeof(accountNumber) - 1);
  noecho();
  curs_set(0);

  int valid = input != ERR && accountNumber[0] != '\0';
  for (size_t i = 0; accountNumber[i]; i++)
    if (!isdigit((unsigned char)accountNumber[i])) valid = 0;
  errno = 0;
  long number = strtol(accountNumber, NULL, 10);
  if (errno || number > INT_MAX) valid = 0;

  int result = 0;
  if (!valid) {
    result = 1;
  } else if (send_message(sock, accountNumber) < 0 || accountList(accountNumber) < 0) {
    result = 1;
  } else {
    char exitMessage[MAX] = "exit";
    send_message(sock, exitMessage);
  }

  endwin();
  close(sock);
  if (!valid) fprintf(stderr, "Enter a numeric account number from 0 to %d.\n", INT_MAX);
  else if (result) fprintf(stderr, "Server disconnected or returned an invalid response.\n");
  return result;
}


int client_init()
{
  printf("create stream socket\n");
  sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
  if (sock < 0)
  {
    printf("socket call failed\n");
    return -1;
  }
  printf("fill server address with host IP and Port number\n");
  server_addr.sin_family = AF_INET;
  server_addr.sin_addr.s_addr = inet_addr(SERVER_IP);
  server_addr.sin_port = htons(SERVER_PORT);
  printf("connect to server");
  r = connect(sock, (struct sockaddr*)&server_addr, sizeof(server_addr));
  if (r<0)
  {
    printf("connect failed\n");
    close(sock);
    return -1;
  }
  printf("connected ok  ...\n");
  
  printf("client init done\n");
  return 0;
}
