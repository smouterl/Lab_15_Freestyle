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

// define some constants 
#define MAX 256
#define SERVER_HOST "localhost"
#define SERVER_IP "127.0.0.1" //"127.0.0.1" $hostname -I
#define BUFLEN 256
#define SERVER_PORT 1234

#define MAX_ACCOUNTS 10
#define MAX_TRNASACTION_HISTORY = 256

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
typedef struct {
  char username[MAX];
  char password[MAX];
  char accounts[MAX_ACCOUNTS][2][MAX_TRNASACTION_HISTORY];
} Accounts;


int main (void) {

  char line[MAX];
  char accountnumber[MAX] = {0};

  client_init();
  initscr();              // Start curses mode
  cbreak();               // Disable line buffering (read keys immediately)
  noecho();               // Don't print user keystrokes to the screen
  keypad(stdscr, TRUE);   // Enable arrow keys and function keys
  curs_set(0);            // Hide the blinking cursor

  mvprintw(2, 4, "Username: "); // Move to (y=2, x=4) and print
  mvprintw(2, 4, "Password: ");
  // 3. Push buffer changes to the visible terminal
  refresh();
  getch();
  endwin();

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
