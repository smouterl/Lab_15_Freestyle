CC = gcc
CFLAGSC = -Wall -Wextra -lncurses
CFLAGSS = -Wall -Wextra

all: Server Client

Server: Server.c
	$(CC) $(CFLAGSS) -o Server Server.c

Client: Client.c
	$(CC) $(CFLAGSC) -o Client Client.c

ncurses: Client.c
	$(CC) $(CFLAGSC) -o Client Client.c
.PHONY: all clean

clean:
	$(RM) Server Client