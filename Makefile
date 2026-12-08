CC = gcc
CFLAGS = -Wall -Wextra

all: Server Client ncursesTest

Server: Server.c
	$(CC) $(CFLAGS) -o Server Server.c

Client: Client.c
	$(CC) $(CFLAGS) -o Client Client.c -lncurses

ncursesTest: ncursesTest.c
	$(CC) $(CFLAGS) -o ncursesTest ncursesTest.c -lncurses

.PHONY: all clean

clean:
	$(RM) Server Client ncursesTest