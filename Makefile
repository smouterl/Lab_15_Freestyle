CC = gcc
CFLAGS = -Wall -Wextra

all: Server Client

Server: Server.c
	$(CC) $(CFLAGSS) -o Server Server.c

Client: Client.c
	$(CC) $(CFLAGS) -o Client Client.c 

ncursesTest: ncursesTest.c
	$(CC) $(CFLAGS) -o ncursesTest ncursesTest.c -lncurses

.PHONY: all clean

clean:
	$(RM) Server Client