# Lab 15 — Multi-Client Banking GUI

Lab 15 builds on the TCP banking program from Lab 14 by adding an **ncurses terminal GUI** and **support for multiple clients at once**. Users can navigate with the arrow keys and Enter to sign in, create accounts, deposit or withdraw money, transfer funds between accounts, and view transaction history.

The client handles input and display. The server starts a thread for each client, keeps track of who is signed in, and uses a mutex so simultaneous updates cannot overwrite each other. The server saves balances and transaction history in `users.txt`, so they persist across server restarts.

Press **F2** on the login screen to create a lab user. New users start with checking and savings accounts at `$0.00`. 

Both programs accept an IPv4 address and port. When you omit those arguments, they use `SERVER_IP` and `SERVER_PORT` from "account_data.h".

**WARNING:** Use a throwaway password because the server stores passwords as readable text and the TCP connection doesn't use encryption.
