CC = gcc
CFLAGS = -Wall -Wextra

all: Server Client ncursesTest

Server: Server.c account_data.h
	$(CC) $(CFLAGS) -pthread -o Server Server.c -lcrypt

Client: Client.c account_data.h
	$(CC) $(CFLAGS) -o Client Client.c -lncurses

ncursesTest: ncursesTest.c
	$(CC) $(CFLAGS) -o ncursesTest ncursesTest.c -lncurses

.PHONY: all clean

clean:
	$(RM) Server Client ncursesTest
