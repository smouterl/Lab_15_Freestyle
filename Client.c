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



int main (void) {

  char line[MAX];
  char accountnumber[MAX] = {0};

  if (client_init() < 0) return 1;

  printf("Enter account number: ");
  if (fgets(accountnumber, sizeof(accountnumber), stdin) == NULL) {
    close(sock);
    return 0;
  }
  accountnumber[strcspn(accountnumber, "\n")] = '\0';
  if (send_message(sock, accountnumber) < 0) {
    perror("send account");
    close(sock);
    return 1;
  }

  do {
    printf("Enter command (withdraw <amount>, deposit <amount>, balance, exit): ");
    memset(line, 0, sizeof(line));
    if (fgets(line, MAX, stdin) == NULL) break;
    line[strcspn(line, "\n")] = '\0';
    if (send_message(sock, line) < 0) {
      perror("send command");
      break;
    }

    if (strcmp(line, "exit") == 0) {
        printf("Exiting client.\n");
        break;
    }

    if (receive_message(sock, line) < 0) {
      fprintf(stderr, "Server disconnected.\n");
      break;
    }
    printf("%s\n", line);

  } while (1);

  close(sock);
  return 0;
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
