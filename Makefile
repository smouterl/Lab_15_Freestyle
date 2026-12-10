CC = gcc
CFLAGS = -Wall -Wextra

all: Server Client

Server: Server.c account_data.h
	$(CC) $(CFLAGS) -pthread -o Server Server.c

Client: Client.c account_data.h
	$(CC) $(CFLAGS) -o Client Client.c -lncurses

.PHONY: all clean

clean:
	$(RM) Server Client ncursesTest
