CC = gcc
CFLAGSC = -Wall -Wextra -lncurses
CFLAGSS = -Wall -Wextra

all: Server Client

Server: Server.c
	$(CC) $(CFLAGS) -o Server Server.c

Client: Client.c
	$(CC) $(CFLAGS) -o Client Client.c

.PHONY: all clean

clean:
	$(RM) Server Client