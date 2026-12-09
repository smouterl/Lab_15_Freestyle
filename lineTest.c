void lineDrawer() {
    int yMax = getmaxy(stdscr);
    int xMax = getmaxx(stdscr);
    int length = xMax - 2; // Length of the line to draw
    for(int y = 0; y < yMax; y++) {
        for(int x = 0; x < xMax; x++) {
            mvhline(y, x, ACS_HLINE, length);
        }
    }
    
}