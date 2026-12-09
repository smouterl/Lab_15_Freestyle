/*
* Checks if a username and password are valid.
* Allows for new account creation.
* Uses ncurses for the user interface.
*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ncurses.h>

#define MAX 50

int verifyUsernameAndPassword(char *username, char *password, FILE *file);
int createNewAccount(char *username, char *password, FILE *file);
void getMaskedPassword(char *password);
void drawScreen();

int main() {
    FILE *file = fopen("accounts.txt", "a+");

    char username[MAX];
    char password[MAX];

    // Initialize ncurses
    initscr();
    cbreak();
    noecho();
    keypad(stdscr, TRUE);
    curs_set(1);

    // Initialize colors
    start_color();
    init_pair(1, COLOR_GREEN, COLOR_BLACK);
    init_pair(2, COLOR_RED, COLOR_BLACK);
    init_pair(3, COLOR_CYAN, COLOR_BLACK);

    drawScreen();

    if (file == NULL) {
        attron(COLOR_PAIR(2));
        mvprintw(7, 3, "Error opening accounts file.");
        attroff(COLOR_PAIR(2));

        getch();
        endwin();
        return 1;
    }

    rewind(file);

    // Get username
    mvprintw(5, 3, "Username: ");
    echo();
    getnstr(username, MAX - 1);
    noecho();

    // Get password
    mvprintw(7, 3, "Password: ");
    refresh();
    getMaskedPassword(password);

    curs_set(0);

    int result = verifyUsernameAndPassword(username, password, file);

    if (result == -2) {
        attron(COLOR_PAIR(2));
        mvprintw(10, 3, "Error reading accounts file.");
        attroff(COLOR_PAIR(2));

    } else if (result == 0) {
        attron(COLOR_PAIR(1));
        mvprintw(10, 3, "Login successful!");
        attroff(COLOR_PAIR(1));

    } else if (result == -3) {
        attron(COLOR_PAIR(2));
        mvprintw(10, 3, "Incorrect password.");
        attroff(COLOR_PAIR(2));

    } else {
        attron(COLOR_PAIR(2));
        mvprintw(10, 3, "Username not found.");
        attroff(COLOR_PAIR(2));

        mvprintw(12, 3, "Create a new account? (y/n): ");
        refresh();

        int choice = getch();

        if (choice == 'y' || choice == 'Y') {
            file = fopen("accounts.txt", "a");

            if (createNewAccount(username, password, file) == 0) {
                attron(COLOR_PAIR(1));
                mvprintw(14, 3, "Account created successfully!");
                attroff(COLOR_PAIR(1));
            } else {
                attron(COLOR_PAIR(2));
                mvprintw(14, 3, "Error creating account.");
                attroff(COLOR_PAIR(2));
            }

        } else {
            mvprintw(14, 3, "Exiting program.");
        }
    }
    mvprintw(LINES - 2, 3, "Press any key to exit...");
    refresh();
    getch();
    endwin();

    return 0;
}


int verifyUsernameAndPassword(char *username, char *password, FILE *file) {
    char file_username[MAX];
    char file_password[MAX];

    if (file == NULL) {
        return -2;
    }

    while (fscanf(file, "%49s %49s",  file_username, file_password) == 2) {

        if (strcmp(username, file_username) == 0) {
            if (strcmp(password, file_password) == 0) {
                fclose(file);
                return 0;
            }
            fclose(file);
            return -3;
        }
    }

    int error = ferror(file);
    fclose(file);

    if (error) {
        return -2;
    }

    return -1;
}


int createNewAccount(char *username, char *password, FILE *file) {
    if (file == NULL) {
        return -1;
    }
    // Credentials cannot contain spaces
    if (strlen(username) == 0 || strlen(password) == 0 || strpbrk(username, " \t\r\n") != NULL || strpbrk(password, " \t\r\n") != NULL) {
        fclose(file);
        return -1;
    }
    int result = fprintf(file, "%s %s\n", username, password);

    int closeResult = fclose(file);

    if (result < 0 || closeResult == EOF) {
        return -1;
    }

    return 0;
}


void getMaskedPassword(char *password) {
    int ch;
    int index = 0;
    int y, x;

    getyx(stdscr, y, x);

    while ((ch = getch()) != '\n' && ch != KEY_ENTER) {

        // Handle backspace
        if (ch == KEY_BACKSPACE || ch == 127 || ch == 8) {

            if (index > 0) {
                index--;

                mvaddch(y, x + index, ' ');
                move(y, x + index);
            }
        // Handle regular characters
        } else if (ch >= 33 && ch <= 126 && index < MAX - 1) {

            password[index] = ch;
            index++;

            addch('*');
        }
        refresh();
    }
    password[index] = '\0';
}


void drawScreen() {
    clear();
    box(stdscr, 0, 0);

    attron(A_BOLD | COLOR_PAIR(3));

    mvprintw(1, (COLS - 14) / 2, "BANKING SYSTEM");

    attroff(A_BOLD | COLOR_PAIR(3));

    // Horizontal divider
    mvhline(2, 1, ACS_HLINE, COLS - 2);
    mvaddch(2, 0, ACS_LTEE);
    mvaddch(2, COLS - 1, ACS_RTEE);

    mvprintw(3, (COLS - 13) / 2, "Account Login");

    refresh();
}