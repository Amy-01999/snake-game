#include <ncurses.h>
#include <vector>
#include <random>
#include <chrono>
#include <algorithm>
using namespace std;

struct Point {
    int x, y;
};

enum class Direction { Up, Down, Left, Right };

const int WIDTH = 20;
const int HEIGHT = 20;

// color pair numbers
const int C_FLOOR1 = 1;
const int C_FLOOR2 = 2;
const int C_WALL   = 3;
const int C_SNAKE  = 4;
const int C_HEAD   = 5;
const int C_APPLE  = 6;
const int C_TEXT   = 7;
const int C_ALERT  = 8;

mt19937 rng{random_device{}()};

bool isSnake(const vector<Point>& snake, int x, int y)
{
    for (const Point& segment : snake) {
        if (segment.x == x && segment.y == y) {
            return true;
        }
    }
    return false;
}

Point placeApple(const vector<Point>& snake)
{
    Point apple;
    do {
        apple.x = uniform_int_distribution<int>(0, WIDTH - 1)(rng);
        apple.y = uniform_int_distribution<int>(0, HEIGHT - 1)(rng);
    } while (isSnake(snake, apple.x, apple.y));
    return apple;
}

void setupColors()
{
    if (!has_colors()) return;
    start_color();

    if (COLORS >= 256) {
        // richer shades (numbers from the xterm 256 color chart)
        init_pair(C_FLOOR1, COLOR_WHITE, 235);
        init_pair(C_FLOOR2, COLOR_WHITE, 237);
        init_pair(C_WALL,   COLOR_WHITE, 24);
        init_pair(C_SNAKE,  COLOR_WHITE, 40);
        init_pair(C_HEAD,   COLOR_WHITE, 220);
        init_pair(C_APPLE,  COLOR_WHITE, 196);
    }
    else {
        // basic 8 colors
        init_pair(C_FLOOR1, COLOR_WHITE, COLOR_BLACK);
        init_pair(C_FLOOR2, COLOR_WHITE, COLOR_BLACK);
        init_pair(C_WALL,   COLOR_WHITE, COLOR_BLUE);
        init_pair(C_SNAKE,  COLOR_WHITE, COLOR_GREEN);
        init_pair(C_HEAD,   COLOR_WHITE, COLOR_YELLOW);
        init_pair(C_APPLE,  COLOR_WHITE, COLOR_RED);
    }
    init_pair(C_TEXT,  COLOR_WHITE, COLOR_BLACK);
    init_pair(C_ALERT, COLOR_RED,   COLOR_BLACK);
}

// Draw one board square (2 characters wide) in a given color.
// Board coordinates start at 0; the +1 leaves room for the border.
void drawCell(int x, int y, int pair)
{
    attron(COLOR_PAIR(pair));
    mvaddstr(y + 1, (x + 1) * 2, "  ");
    attroff(COLOR_PAIR(pair));
}

void drawBoard(const vector<Point>& snake, Point apple, int score)
{
    erase();

    // checkerboard floor
    for (int y = 0; y < HEIGHT; y++) {
        for (int x = 0; x < WIDTH; x++) {
            drawCell(x, y, (x + y) % 2 == 0 ? C_FLOOR1 : C_FLOOR2);
        }
    }

    // walls (one square outside the board on every side)
    for (int x = -1; x <= WIDTH; x++) {
        drawCell(x, -1, C_WALL);
        drawCell(x, HEIGHT, C_WALL);
    }
    for (int y = -1; y <= HEIGHT; y++) {
        drawCell(-1, y, C_WALL);
        drawCell(WIDTH, y, C_WALL);
    }

    // snake body, then head on top, then apple
    for (const Point& s : snake) {
        drawCell(s.x, s.y, C_SNAKE);
    }
    drawCell(snake[0].x, snake[0].y, C_HEAD);
    drawCell(apple.x, apple.y, C_APPLE);

    attron(COLOR_PAIR(C_TEXT));
    mvprintw(HEIGHT + 3, 0, "Score: %d   (arrows or WASD to move, q to quit)", score);
    attroff(COLOR_PAIR(C_TEXT));

    refresh();
}

bool isDead(const vector<Point>& snake, Point next, bool eating)
{
    if (next.x < 0 || next.x >= WIDTH || next.y < 0 || next.y >= HEIGHT) {
        return true;
    }
    size_t bodyCount = eating ? snake.size() : snake.size() - 1;
    for (size_t i = 0; i < bodyCount; i++) {
        if (snake[i].x == next.x && snake[i].y == next.y) {
            return true;
        }
    }
    return false;
}

bool tick(vector<Point>& snake, Direction dir, Point& apple, int& score)
{
    Point newHead = snake[0];
    if (dir == Direction::Up)    newHead.y--;
    if (dir == Direction::Down)  newHead.y++;
    if (dir == Direction::Left)  newHead.x--;
    if (dir == Direction::Right) newHead.x++;

    bool eating = (newHead.x == apple.x && newHead.y == apple.y);

    if (isDead(snake, newHead, eating)) {
        return false;
    }

    snake.insert(snake.begin(), newHead);

    if (eating) {
        score++;
        apple = placeApple(snake);
    }
    else {
        snake.pop_back();
    }
    return true;
}

int main()
{
    initscr();              // start ncurses mode
    noecho();               // don't print typed keys
    curs_set(0);            // hide the cursor
    keypad(stdscr, TRUE);   // enable arrow keys
    setupColors();

    bool quit = false;
    int best = 0;           // best score this session

    while (!quit) {         // outer loop: one pass = one round of the game
        // set up a fresh round
        vector<Point> snake = { {10, 10}, {9, 10}, {8, 10} };  // index 0 = head
        Direction dir = Direction::Right;
        Direction nextDir = dir;
        Point apple = placeApple(snake);
        int score = 0;
        bool alive = true;

        timeout(10);        // getch() waits at most 10 ms while playing
        auto lastTick = chrono::steady_clock::now();

        while (alive) {     // inner loop: one round
            // 1. read input
            int key = getch();
            if (key == 'q') {
                quit = true;
                break;
            }
            if ((key == KEY_UP    || key == 'w') && dir != Direction::Down)  nextDir = Direction::Up;
            if ((key == KEY_DOWN  || key == 's') && dir != Direction::Up)    nextDir = Direction::Down;
            if ((key == KEY_LEFT  || key == 'a') && dir != Direction::Right) nextDir = Direction::Left;
            if ((key == KEY_RIGHT || key == 'd') && dir != Direction::Left)  nextDir = Direction::Right;

            // 2. update when enough time has passed
            auto now = chrono::steady_clock::now();
            int interval = max(50, 120 - score * 3);
            auto elapsed = chrono::duration_cast<chrono::milliseconds>(now - lastTick).count();
            if (elapsed >= interval) {
                lastTick = now;
                dir = nextDir;
                alive = tick(snake, dir, apple, score);
            }

            // 3. draw
            drawBoard(snake, apple, score);
        }

        if (quit) break;    // player pressed q mid-game

        // round over: show the result and ask what to do next
        best = max(best, score);
        attron(COLOR_PAIR(C_ALERT));
        mvprintw(HEIGHT + 4, 0, "Game over! Score: %d   Best: %d", score, best);
        attroff(COLOR_PAIR(C_ALERT));
        attron(COLOR_PAIR(C_TEXT));
        mvprintw(HEIGHT + 5, 0, "Press R to play again or Q to quit.");
        attroff(COLOR_PAIR(C_TEXT));
        refresh();

        flushinp();         // discard keys mashed during the crash
        timeout(-1);        // wait forever for a key
        int choice;
        do {
            choice = getch();
        } while (choice != 'r' && choice != 'R' && choice != 'q' && choice != 'Q');

        if (choice == 'q' || choice == 'Q') {
            quit = true;
        }
    }

    endwin();               // restore the terminal
}
