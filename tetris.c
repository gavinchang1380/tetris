#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <termios.h>
#include <fcntl.h>

#define WIDTH 10
#define HEIGHT 20
#define BLOCK_SIZE 4

// 方块形状定义 [7种][4旋转方向][4x4]
int shapes[7][4][4][4] = {
    // I
    {
        {{0,0,0,0},{1,1,1,1},{0,0,0,0},{0,0,0,0}},
        {{0,0,1,0},{0,0,1,0},{0,0,1,0},{0,0,1,0}},
        {{0,0,0,0},{0,0,0,0},{1,1,1,1},{0,0,0,0}},
        {{0,1,0,0},{0,1,0,0},{0,1,0,0},{0,1,0,0}}
    },
    // O
    {
        {{0,0,0,0},{0,1,1,0},{0,1,1,0},{0,0,0,0}},
        {{0,0,0,0},{0,1,1,0},{0,1,1,0},{0,0,0,0}},
        {{0,0,0,0},{0,1,1,0},{0,1,1,0},{0,0,0,0}},
        {{0,0,0,0},{0,1,1,0},{0,1,1,0},{0,0,0,0}}
    },
    // T
    {
        {{0,0,0,0},{1,1,1,0},{0,1,0,0},{0,0,0,0}},
        {{0,1,0,0},{1,1,0,0},{0,1,0,0},{0,0,0,0}},
        {{0,1,0,0},{1,1,1,0},{0,0,0,0},{0,0,0,0}},
        {{0,1,0,0},{0,1,1,0},{0,1,0,0},{0,0,0,0}}
    },
    // S
    {
        {{0,0,0,0},{0,1,1,0},{1,1,0,0},{0,0,0,0}},
        {{0,1,0,0},{0,1,1,0},{0,0,1,0},{0,0,0,0}},
        {{0,0,0,0},{0,0,1,1},{0,1,1,0},{0,0,0,0}},
        {{1,0,0,0},{1,1,0,0},{0,1,0,0},{0,0,0,0}}
    },
    // Z
    {
        {{0,0,0,0},{1,1,0,0},{0,1,1,0},{0,0,0,0}},
        {{0,0,1,0},{0,1,1,0},{0,1,0,0},{0,0,0,0}},
        {{0,0,0,0},{1,1,0,0},{0,1,1,0},{0,0,0,0}},
        {{0,1,0,0},{1,1,0,0},{1,0,0,0},{0,0,0,0}}
    },
    // J
    {
        {{0,0,0,0},{1,1,1,0},{0,0,1,0},{0,0,0,0}},
        {{0,1,0,0},{0,1,0,0},{1,1,0,0},{0,0,0,0}},
        {{1,0,0,0},{1,1,1,0},{0,0,0,0},{0,0,0,0}},
        {{0,1,1,0},{0,1,0,0},{0,1,0,0},{0,0,0,0}}
    },
    // L
    {
        {{0,0,0,0},{1,1,1,0},{1,0,0,0},{0,0,0,0}},
        {{1,1,0,0},{0,1,0,0},{0,1,0,0},{0,0,0,0}},
        {{0,0,1,0},{1,1,1,0},{0,0,0,0},{0,0,0,0}},
        {{0,1,0,0},{0,1,0,0},{0,1,1,0},{0,0,0,0}}
    }
};

// 颜色代码
const char* colors[] = {
    "\033[36m",  // I - 青色
    "\033[33m",  // O - 黄色
    "\033[35m",  // T - 紫色
    "\033[32m",  // S - 绿色
    "\033[31m",  // Z - 红色
    "\033[34m",  // J - 蓝色
    "\033[93m"   // L - 亮黄
};

// 游戏状态
int board[HEIGHT][WIDTH];
int currentShape, currentRotation, currentX, currentY;
int nextShape;
int score, lines, level;
int gameOver;

// 终端设置
struct termios oldTermios;

void setupTerminal() {
    struct termios newTermios;
    tcgetattr(STDIN_FILENO, &oldTermios);
    newTermios = oldTermios;
    newTermios.c_lflag &= ~(ICANON | ECHO);
    tcsetattr(STDIN_FILENO, TCSANOW, &newTermios);
    fcntl(STDIN_FILENO, F_SETFL, O_NONBLOCK);
}

void restoreTerminal() {
    tcsetattr(STDIN_FILENO, TCSANOW, &oldTermios);
}

int kbhit() {
    int ch = getchar();
    if (ch != EOF) {
        ungetc(ch, stdin);
        return 1;
    }
    return 0;
}

int getch() {
    return getchar();
}

void clearScreen() {
    printf("\033[2J\033[H");
}

void initGame() {
    memset(board, 0, sizeof(board));
    srand(time(NULL));
    currentShape = rand() % 7;
    nextShape = rand() % 7;
    currentRotation = 0;
    currentX = WIDTH / 2 - 2;
    currentY = 0;
    score = 0;
    lines = 0;
    level = 1;
    gameOver = 0;
}

int checkCollision(int shape, int rot, int x, int y) {
    for (int i = 0; i < BLOCK_SIZE; i++) {
        for (int j = 0; j < BLOCK_SIZE; j++) {
            if (shapes[shape][rot][i][j]) {
                int nx = x + j;
                int ny = y + i;
                if (nx < 0 || nx >= WIDTH || ny >= HEIGHT) return 1;
                if (ny >= 0 && board[ny][nx]) return 1;
            }
        }
    }
    return 0;
}

void lockPiece() {
    for (int i = 0; i < BLOCK_SIZE; i++) {
        for (int j = 0; j < BLOCK_SIZE; j++) {
            if (shapes[currentShape][currentRotation][i][j]) {
                int y = currentY + i;
                int x = currentX + j;
                if (y >= 0) board[y][x] = currentShape + 1;
            }
        }
    }
}

void clearLines() {
    int linesCleared = 0;
    for (int i = HEIGHT - 1; i >= 0; i--) {
        int full = 1;
        for (int j = 0; j < WIDTH; j++) {
            if (!board[i][j]) { full = 0; break; }
        }
        if (full) {
            linesCleared++;
            for (int k = i; k > 0; k--) {
                memcpy(board[k], board[k-1], sizeof(board[0]));
            }
            memset(board[0], 0, sizeof(board[0]));
            i++;
        }
    }
    // 计分
    if (linesCleared == 1) score += 100 * level;
    else if (linesCleared == 2) score += 300 * level;
    else if (linesCleared == 3) score += 500 * level;
    else if (linesCleared == 4) score += 800 * level;
    lines += linesCleared;
    level = lines / 10 + 1;
}

void spawnPiece() {
    currentShape = nextShape;
    nextShape = rand() % 7;
    currentRotation = 0;
    currentX = WIDTH / 2 - 2;
    currentY = 0;
    if (checkCollision(currentShape, currentRotation, currentX, currentY)) {
        gameOver = 1;
    }
}

void rotatePiece() {
    int newRot = (currentRotation + 1) % 4;
    if (!checkCollision(currentShape, newRot, currentX, currentY)) {
        currentRotation = newRot;
    }
}

void movePiece(int dx) {
    if (!checkCollision(currentShape, currentRotation, currentX + dx, currentY)) {
        currentX += dx;
    }
}

void dropPiece() {
    if (!checkCollision(currentShape, currentRotation, currentX, currentY + 1)) {
        currentY++;
    } else {
        lockPiece();
        clearLines();
        spawnPiece();
    }
}

void hardDrop() {
    while (!checkCollision(currentShape, currentRotation, currentX, currentY + 1)) {
        currentY++;
        score += 2;
    }
    lockPiece();
    clearLines();
    spawnPiece();
}

void drawBlock(int colorIndex) {
    if (colorIndex == 0) {
        printf("  ");
    } else {
        printf("%s[]\033[0m", colors[colorIndex - 1]);
    }
}

void draw() {
    clearScreen();

    // 标题
    printf("\033[1m==== 俄罗斯方块 ====\033[0m\n\n");

    // 游戏区域
    printf("下一个:\n");
    for (int i = 0; i < BLOCK_SIZE; i++) {
        for (int j = 0; j < BLOCK_SIZE; j++) {
            if (shapes[nextShape][0][i][j]) {
                printf("%s[]\033[0m", colors[nextShape]);
            } else {
                printf("  ");
            }
        }
        printf("\n");
    }
    printf("\n");

    // 分数
    printf("分数: %d\n", score);
    printf("行数: %d\n", lines);
    printf("等级: %d\n\n", level);

    // 游戏区域边框
    printf("┌");
    for (int i = 0; i < WIDTH * 2; i++) printf("─");
    printf("┐\n");

    // 绘制游戏区域（包含当前方块）
    for (int i = 0; i < HEIGHT; i++) {
        printf("│");
        for (int j = 0; j < WIDTH; j++) {
            int color = board[i][j];
            // 检查当前方块
            for (int si = 0; si < BLOCK_SIZE && color == 0; si++) {
                for (int sj = 0; sj < BLOCK_SIZE; sj++) {
                    if (shapes[currentShape][currentRotation][si][sj]) {
                        if (currentX + sj == j && currentY + si == i) {
                            color = currentShape + 1;
                        }
                    }
                }
            }
            drawBlock(color);
        }
        printf("│\n");
    }

    printf("└");
    for (int i = 0; i < WIDTH * 2; i++) printf("─");
    printf("┘\n\n");

    printf("操作: A左 D右 W旋转 S加速 空格硬降 Q退出\n");
}

void showGameOver() {
    printf("\n\n");
    printf("╔══════════════════════╗\n");
    printf("║     游戏结束!        ║\n");
    printf("║     最终分数: %d      ║\n", score);
    printf("║     消除行数: %d      ║\n", lines);
    printf("╚══════════════════════╝\n");
    printf("\n按任意键退出...\n");
    getch();
}

int main() {
    setupTerminal();
    initGame();

    int dropCounter = 0;
    int dropSpeed = 30;  // 帧数间隔，越小越快

    while (!gameOver) {
        draw();

        // 处理输入
        if (kbhit()) {
            char key = getch();
            switch (key) {
                case 'a': case 'A': movePiece(-1); break;
                case 'd': case 'D': movePiece(1); break;
                case 'w': case 'W': rotatePiece(); break;
                case 's': case 'S': dropPiece(); score += 1; break;
                case ' ': hardDrop(); break;
                case 'q': case 'Q':
                    restoreTerminal();
                    return 0;
            }
        }

        // 自动下落
        dropCounter++;
        if (dropCounter >= dropSpeed - (level - 1) * 2) {
            dropPiece();
            dropCounter = 0;
        }

        // 延迟控制游戏速度
        usleep(50000);  // 50ms
    }

    draw();
    showGameOver();
    restoreTerminal();
    return 0;
}
