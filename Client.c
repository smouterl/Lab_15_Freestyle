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

int main (void) {

  int n, number, k;
  char line[MAX], *bank;
  char accountnumber[MAX] = {0};

  initscr();              // Start curses mode
  cbreak();               // Disable line buffering (read keys immediately)
  noecho();               // Don't print user keystrokes to the screen
  keypad(stdscr, TRUE);   // Enable arrow keys and function keys
  curs_set(0);            // Hide the blinking cursor

  //client_init();

  mvprintw(2, 4, "Username: "); // Move to (y=2, x=4) and print
  mvprintw(2, 4, "Password: ");
  // 3. Push buffer changes to the visible terminal
  refresh();
  getch();

  printf("Enter account number: ");
  fgets(accountnumber, sizeof(accountnumber), stdin);
  accountnumber[strlen(accountnumber)-1] = 0; //remove the \n
  k = write(sock, accountnumber, MAX); 

  do {
    printf("Enter command (withdraw <amount>, deposit <amount>, balance, exit): ");
    bzero(line, MAX);
    fgets(line, MAX, stdin);
    line[strlen(line)-1] = 0; //remove the \n
    n = write(sock, line, MAX);

    if (strcmp(line, "exit") == 0) {
        printf("Exiting client.\n");
        break;
    }

    bzero(line, MAX);
    n = read(sock, line, MAX);
    printf("%s\n", line);

  } while (1);

  close(sock);
  endwin();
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
    return -1;
  }
  printf("connected ok  ...\n");
  
  printf("client init done\n");
  return 0;
}