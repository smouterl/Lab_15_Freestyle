/* TCP banking client with the ncurses menus from the lab prototype. */
#include <arpa/inet.h>
#include <errno.h>
#include <ncurses.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
#include "account_data.h"

/* TCP may split a fixed-size message across several reads or writes. */
static int send_message(int fd, const char *text)
{
    char message[MAX] = {0};
    if (strlen(text) >= sizeof(message)) return -1;
    strcpy(message, text);
    size_t total = 0;
    while (total < MAX) {
        ssize_t n = send(fd, message + total, MAX - total, MSG_NOSIGNAL);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) return -1;
        total += (size_t)n;
    }
    explicit_bzero(message, sizeof(message));
    return 0;
}

static int receive_message(int fd, char message[MAX])
{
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

static int bankRequest(int fd, const char *command, char response[MAX])
{
    if (send_message(fd, command) < 0 || receive_message(fd, response) < 0) return -1;
    return 0;
}

static void drawLine(int row, int col, const char *text)
{
    if (row < LINES - 1 && col < COLS - 1)
        mvaddnstr(row, col, text, COLS - col - 1);
}

static int waitMessage(const char *title, const char *message)
{
    clear();
    drawLine(1, 2, title);
    drawLine(3, 2, message);
    drawLine(5, 2, "Press any key to continue.");
    refresh();
    return getch() == ERR ? -1 : 0;
}

static void drawChoices(const char *items[], int count, int highlight,
                        int row, int column, int width, int visible)
{
    int first = highlight < visible ? 0 : highlight - visible + 1;
    for (int i = first; i < count && i < first + visible; i++) {
        if (i == highlight) attron(A_REVERSE);
        mvaddnstr(row + i - first, column, items[i], width);
        attroff(A_REVERSE);
    }
}

static int chooseMenu(const char *title, const char *subtitle,
                      const char *items[], int count, int *highlight, const char *status)
{
    while (1) {
        erase();
        if (LINES < 12 || COLS < 35) {
            drawLine(0, 0, "Enlarge the terminal, or press Esc.");
        } else {
            drawLine(1, 2, title);
            if (subtitle) drawLine(3, 2, subtitle);
            if (status) drawLine(5, 2, "Select an action:");
            int statusRow = LINES > 15 ? 12 : LINES - 4;
            drawChoices(items, count, *highlight, 7, 4, COLS - 5, statusRow - 7);
            if (status) drawLine(statusRow, 2, status);
            drawLine(LINES - 2, 2, "Up/Down and Enter. Esc to go back.");
        }
        refresh();
        int key = getch();
        if (key == ERR || key == 27) return -1;
        if (key == KEY_UP) *highlight = (*highlight + count - 1) % count;
        if (key == KEY_DOWN) *highlight = (*highlight + 1) % count;
        if ((key == '\n' || key == '\r' || key == KEY_ENTER) && LINES >= 12 && COLS >= 35)
            return *highlight;
    }
}

static WINDOW *newDialog(int rows, int preferredWidth)
{
    if (LINES < rows || COLS < 35) return NULL;
    int width = COLS < preferredWidth ? COLS : preferredWidth;
    WINDOW *dialog = newwin(rows, width, (LINES - rows) / 2, (COLS - width) / 2);
    if (dialog) keypad(dialog, TRUE);
    return dialog;
}

static int editField(WINDOW *dialog, int row, int column, char *text, int limit, int masked)
{
    int length = (int)strlen(text);
    int width = getmaxx(dialog) - column - 2;
    curs_set(1);
    int key;
    for (;;) {
        int first = length >= width ? length - width + 1 : 0;
        mvwhline(dialog, row, column, ' ', width);
        wmove(dialog, row, column);
        for (int i = first; i < length; i++) waddch(dialog, masked ? '*' : text[i]);
        wrefresh(dialog);
        key = wgetch(dialog);
        if (key == ERR || key == 27 || key == KEY_RESIZE || key == KEY_F(2) ||
            key == '\n' || key == '\r' || key == KEY_ENTER) break;
        if ((key == KEY_BACKSPACE || key == 127 || key == '\b') && length > 0) {
            length--;
        } else if (key >= 32 && key <= 126 && length < limit) {
            text[length++] = (char)key;
        }
    }
    text[length] = '\0';
    curs_set(0);
    return key;
}

static int promptText(const char *label, char *text, int limit)
{
    WINDOW *dialog = newDialog(7, 44);
    if (!dialog) return -1;
    box(dialog, 0, 0);
    mvwaddnstr(dialog, 1, 2, label, getmaxx(dialog) - 4);
    mvwaddnstr(dialog, 5, 2, "Enter to submit. Esc to cancel.", getmaxx(dialog) - 4);
    text[0] = '\0';
    int key = editField(dialog, 3, 2, text, limit, 0);
    delwin(dialog);
    touchwin(stdscr);
    return key == '\n' || key == '\r' || key == KEY_ENTER ? 0 : -1;
}

/* LIST and HISTORY return an OK count, then that many text rows. */
static int readRows(int fd, const char *command, char rows[][MAX], int capacity)
{
    char response[MAX];
    if (bankRequest(fd, command, response) < 0) return -1;
    if (strncmp(response, "ERR ", 4) == 0) {
        waitMessage("Server error", response + 4);
        return -1;
    }
    if (strncmp(response, "OK ", 3) != 0) return -1;
    char *end;
    long count = strtol(response + 3, &end, 10);
    if (end == response + 3 || *end || count < 0 || count > capacity) return -1;
    for (int i = 0; i < count; i++) {
        if (receive_message(fd, rows[i]) < 0) return -1;
    }
    return (int)count;
}

static int loginScreen(int fd, char username[MAX_USERNAME + 1])
{
    int registering = 0;
    char status[MAX] = "";
    username[0] = '\0';
    for (;;) {
        erase();
        refresh();
        WINDOW *dialog = newDialog(12, 66);
        if (!dialog) {
            drawLine(0, 0, "Enlarge the terminal, or press Esc.");
            refresh();
            int key = getch();
            if (key == 27 || key == ERR) return 0;
            continue;
        }
        int width = getmaxx(dialog);
        const char *title = registering ? "=== CREATE USER ===" : "=== LOGIN ===";
        box(dialog, 0, 0);
        mvwaddstr(dialog, 1, (width - (int)strlen(title)) / 2, title);
        mvwaddstr(dialog, 3, 3, "Username:");
        mvwaddstr(dialog, 5, 3, "Password:");
        mvwaddnstr(dialog, 7, 3, status, width - 6);
        mvwaddstr(dialog, 9, 3, registering ? "F2 Sign in   Esc to exit" : "F2 Create user   Esc to exit");
        char password[MAX_PASSWORD + 1] = {0};
        int key = editField(dialog, 3, 13, username, MAX_USERNAME, 0);
        if (key == '\n' || key == '\r' || key == KEY_ENTER)
            key = editField(dialog, 5, 13, password, MAX_PASSWORD, 1);
        delwin(dialog);
        if (key == KEY_F(2)) {
            registering = !registering;
            status[0] = '\0';
        }
        if (key == ERR || key == 27 || key == KEY_RESIZE || key == KEY_F(2)) {
            explicit_bzero(password, sizeof(password));
            if (key == ERR || key == 27) return 0;
            continue;
        }
        if (!username[0] || strchr(username, ' ') || !password[0]) {
            explicit_bzero(password, sizeof(password));
            strcpy(status, "Enter a username without spaces and a password.");
            continue;
        }
        char command[MAX], response[MAX];
        snprintf(command, sizeof(command), "%s %s %s", registering ? "REGISTER" : "LOGIN", username, password);
        int result = bankRequest(fd, command, response);
        explicit_bzero(password, sizeof(password));
        explicit_bzero(command, sizeof(command));
        if (result < 0) return -1;
        if (strncmp(response, "OK ", 3) == 0) return 1;
        snprintf(status, sizeof(status), "%s", response + (strncmp(response, "ERR ", 4) == 0 ? 4 : 0));
    }
}

static int fetchHistory(int fd, int account, char rows[HISTORY_ROWS][MAX])
{
    char command[MAX];
    snprintf(command, sizeof(command), "HISTORY %d", account);
    return readRows(fd, command, rows, HISTORY_ROWS);
}

static void drawHistory(char rows[HISTORY_ROWS][MAX], int count, int first, int column)
{
    int width = COLS - column - 1;
    if (width <= 0) return;
    drawLine(1, column, "Transaction History");
    if (count == 0) drawLine(3, column, "No transactions yet.");
    for (int i = first, row = 3; i < count && row + 2 < LINES - 2; i++, row += 4) {
        const char *entry = rows[i];
        const char *action = strstr(entry, " | ");
        const char *balance = action ? strstr(action + 3, " | ") : NULL;
        if (!balance) {
            drawLine(row, column, entry);
            continue;
        }
        int timestampLength = (int)(action - entry);
        int actionLength = (int)(balance - (action + 3));
        mvaddnstr(row, column, entry, timestampLength < width ? timestampLength : width);
        mvaddnstr(row + 1, column, action + 3, actionLength < width ? actionLength : width);
        drawLine(row + 2, column, balance + 3);
    }
}

static int showHistory(int fd, int account)
{
    char rows[HISTORY_ROWS][MAX];
    int count = fetchHistory(fd, account, rows);
    if (count < 0) return -1;
    int first = 0;
    for (;;) {
        erase();
        drawHistory(rows, count, first, 2);
        int visible = (LINES - 4) / 4;
        drawLine(LINES - 2, 2, "Up/Down to scroll. Enter or Esc to go back.");
        refresh();
        int key = getch();
        if (key == ERR) return -1;
        if (key == '\n' || key == '\r' || key == KEY_ENTER || key == 27) return 0;
        if (key == KEY_UP && first > 0) first--;
        if (key == KEY_DOWN && visible > 0 && first + visible < count) first++;
    }
}

static int chooseDestination(int fd, int source, const char *name)
{
    char rows[MAX_ACCOUNTS][MAX];
    int count = readRows(fd, "LIST", rows, MAX_ACCOUNTS);
    if (count < 0) return -1;
    const char *items[MAX_ACCOUNTS];
    int ids[MAX_ACCOUNTS], choices = 0;
    for (int i = 0; i < count; i++) {
        if (i + 1 == source) continue;
        items[choices] = rows[i];
        ids[choices++] = i + 1;
    }
    if (!choices) {
        waitMessage("Transfer", "Create another account before transferring money.");
        return 0;
    }
    char subtitle[MAX];
    snprintf(subtitle, sizeof(subtitle), "Transfer from: %.200s", name);
    int highlight = 0;
    int choice = chooseMenu("Select a destination account:", subtitle, items, choices, &highlight, NULL);
    return choice < 0 ? 0 : ids[choice];
}

static int accountMenu(int fd, int account, const char *row)
{
    const char *items[] = {"Deposit", "Withdraw", "Transfer", "History", "Back"};
    const char *amountLabels[] = {"Enter deposit amount:", "Enter withdraw amount:", "Enter transfer amount:"};
    char title[MAX];
    snprintf(title, sizeof(title), "%s", row);
    char *separator = strrchr(title, ':');
    if (separator && separator > title && separator[-1] == ' ' && strncmp(separator, ": $", 3) == 0)
        separator[-1] = '\0';
    char heading[MAX];
    snprintf(heading, sizeof(heading), "%.220s Account", title);
    char status[MAX] = "";
    int highlight = 0;

    for (;;) {
        char command[MAX], response[MAX];
        snprintf(command, sizeof(command), "BALANCE %d", account);
        if (bankRequest(fd, command, response) < 0) return -1;
        if (strncmp(response, "OK ", 3) != 0) return waitMessage(title, response);
        char balance[MAX];
        snprintf(balance, sizeof(balance), "Balance: %.32s", response + 3);
        int choice = chooseMenu(heading, balance, items, 5, &highlight, status);
        if (choice < 0 || choice == 4) return 0;
        if (choice == 3) {
            if (showHistory(fd, account) < 0) return -1;
            continue;
        }
        int destination = 0;
        if (choice == 2) {
            destination = chooseDestination(fd, account, title);
            if (destination < 0) return -1;
            if (!destination) continue;
        }

        char amount[32];
        if (promptText(amountLabels[choice], amount, sizeof(amount) - 1) < 0) continue;
        if (choice == 2)
            snprintf(command, sizeof(command), "TRANSFER %d %d %s", account, destination, amount);
        else
            snprintf(command, sizeof(command), "%s %d %s", choice == 0 ? "DEPOSIT" : "WITHDRAW", account, amount);
        if (bankRequest(fd, command, response) < 0) return -1;
        if (strncmp(response, "OK ", 3) == 0) {
            const char *actions[] = {"Deposit", "Withdrawal", "Transfer"};
            snprintf(status, sizeof(status), "%s successful. New balance: %.32s",
                     actions[choice], response + 3);
        } else {
            snprintf(status, sizeof(status), "%s", response + (strncmp(response, "ERR ", 4) == 0 ? 4 : 0));
        }
    }
}

static int accountList(int fd, const char *username)
{
    char title[MAX];
    snprintf(title, sizeof(title), "User: %s", username);
    int highlight = 0;
    for (;;) {
        char rows[MAX_ACCOUNTS][MAX];
        int count = readRows(fd, "LIST", rows, MAX_ACCOUNTS);
        if (count < 0) return -1;
        const char *items[MAX_ACCOUNTS + 2];
        for (int i = 0; i < count; i++) items[i] = rows[i];
        items[count] = "Create New Account";
        items[count + 1] = "Exit";
        if (highlight > count + 1) highlight = 0;
        char history[HISTORY_ROWS][MAX];
        int historyAccount = -1, historyCount = 0;
        int choice;
        for (;;) {
            int sideBySide = COLS >= 64 && LINES >= 9;
            if (sideBySide && highlight < count && highlight != historyAccount) {
                historyCount = fetchHistory(fd, highlight + 1, history);
                if (historyCount < 0) return -1;
                historyAccount = highlight;
            }
            erase();
            if (LINES < 7 || COLS < 35) {
                drawLine(0, 0, "Enlarge the terminal, or press Esc.");
            } else {
                int width = sideBySide ? COLS / 2 - 3 : COLS - 3;
                drawLine(0, 2, title);
                drawChoices(items, count + 2, highlight, 3, 2, width, LINES - 5);
                drawLine(LINES - 2, 2, "Up/Down and Enter. Esc to go back.");
                if (sideBySide && highlight < count)
                    drawHistory(history, historyCount, 0, COLS / 2);
            }
            refresh();
            int key = getch();
            if (key == ERR || key == 27) return 0;
            if (key == KEY_UP) highlight = (highlight + count + 1) % (count + 2);
            if (key == KEY_DOWN) highlight = (highlight + 1) % (count + 2);
            if ((key == '\n' || key == '\r' || key == KEY_ENTER) && LINES >= 7 && COLS >= 35) {
                choice = highlight;
                break;
            }
        }
        if (choice == count + 1) return 0;
        if (choice == count) {
            char name[MAX_ACCOUNT_NAME + 1];
            if (promptText("Enter new account name:", name, MAX_ACCOUNT_NAME) < 0) continue;
            char command[MAX], response[MAX];
            snprintf(command, sizeof(command), "CREATE %s", name);
            if (bankRequest(fd, command, response) < 0) return -1;
            if (waitMessage(title, response + (strncmp(response, "OK ", 3) == 0 ? 3 :
                                             strncmp(response, "ERR ", 4) == 0 ? 4 : 0)) < 0) return -1;
        } else if (accountMenu(fd, choice + 1, rows[choice]) < 0) {
            return -1;
        }
    }
}

int main(int argc, char **argv)
{
    struct sockaddr_in address = {0};
    const char *ip = argc > 1 ? argv[1] : "127.0.0.1";
    long port = SERVER_PORT;
    if (argc == 3 && strspn(argv[2], "0123456789") == strlen(argv[2]))
        port = strtol(argv[2], NULL, 10);
    else if (argc >= 3)
        port = 0;
    if (argc > 3 || port < 1 || port > 65535 || inet_pton(AF_INET, ip, &address.sin_addr) != 1) {
        fprintf(stderr, "Usage: %s [server-ipv4 [port]]\n", argv[0]);
        return 1;
    }

    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) {
        perror("socket");
        return 1;
    }
    address.sin_family = AF_INET;
    address.sin_port = htons((unsigned short)port);
    if (connect(fd, (struct sockaddr *)&address, sizeof(address)) < 0) {
        perror("connect");
        close(fd);
        return 1;
    }

    initscr();
    cbreak();
    noecho();
    keypad(stdscr, TRUE);
    curs_set(0);
    char username[MAX_USERNAME + 1];
    int result = loginScreen(fd, username);
    if (result > 0) result = accountList(fd, username);
    endwin();

    if (result == 0) send_message(fd, "EXIT");
    close(fd);
    if (result < 0) fprintf(stderr, "Lost the connection or received an invalid server response.\n");
    return result < 0 ? 1 : 0;
}
