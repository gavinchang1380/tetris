#include <stdio.h>   // 标准输入输出函数
#include <stdlib.h>  // 标准库函数（随机数、内存分配等）
#include <string.h>  // 字符串和内存操作函数
#include <time.h>    // 时间函数（用于随机数种子）
#include <unistd.h>  // UNIX系统调用（usleep等）
#include <termios.h> // 终端控制（用于非阻塞输入）
#include <fcntl.h>   // 文件控制选项

#define WIDTH 10       // 游戏区域宽度（格子数）
#define HEIGHT 20      // 游戏区域高度（格子数）
#define BLOCK_SIZE 4   // 方块矩阵大小（4x4）

/**
 * 方块形状定义
 * 数据结构: [7种形状][4种旋转方向][4行][4列]
 * 7种形状分别是: I, O, T, S, Z, J, L
 * 每种形状有4个旋转方向（0°, 90°, 180°, 270°）
 */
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

/**
 * 方块颜色代码（ANSI转义序列）
 * 索引0-6分别对应形状I,O,T,S,Z,J,L
 * \033[XXm 是ANSI颜色转义码
 */
const char* colors[] = {
    "\033[36m",  // I - 青色
    "\033[33m",  // O - 黄色
    "\033[35m",  // T - 紫色
    "\033[32m",  // S - 绿色
    "\033[31m",  // Z - 红色
    "\033[34m",  // J - 蓝色
    "\033[93m"   // L - 亮黄
};

/**
 * 游戏状态变量
 * board: 游戏区域二维数组，0表示空，1-7表示对应颜色的已锁定方块
 * currentShape: 当前下落方块的形状索引(0-6)
 * currentRotation: 当前方块的旋转方向(0-3)
 * currentX, currentY: 当前方块在游戏区域的坐标（方块左上角）
 * nextShape: 下一个方块的形状索引
 * score: 当前分数
 * lines: 已消除的行数
 * level: 当前等级（影响下落速度）
 * gameOver: 游戏结束标志
 */
int board[HEIGHT][WIDTH];
int currentShape, currentRotation, currentX, currentY;
int nextShape;
int score, lines, level;
int gameOver;

struct termios oldTermios;  // 保存原始终端设置，用于程序退出时恢复

/**
 * 设置终端为非规范模式（非阻塞输入）
 * 关闭行缓冲和回显，实现实时键盘控制
 */
void setupTerminal() {
    struct termios newTermios;
    tcgetattr(STDIN_FILENO, &oldTermios);  // 获取当前终端设置
    newTermios = oldTermios;
    // ICANON: 关闭规范模式（行缓冲）
    // ECHO: 关闭按键回显
    newTermios.c_lflag &= ~(ICANON | ECHO);
    tcsetattr(STDIN_FILENO, TCSANOW, &newTermios);  // 应用新设置
    fcntl(STDIN_FILENO, F_SETFL, O_NONBLOCK);       // 设置非阻塞读取
}

/**
 * 恢复终端到原始设置
 * 在游戏退出时调用，确保终端正常工作
 */
void restoreTerminal() {
    tcsetattr(STDIN_FILENO, TCSANOW, &oldTermios);
}

/**
 * 检测是否有按键按下（非阻塞）
 * @return 1表示有按键，0表示无按键
 */
int kbhit() {
    int ch = getchar();
    if (ch != EOF) {
        ungetc(ch, stdin);  // 将字符放回输入缓冲区
        return 1;
    }
    return 0;
}

/**
 * 读取一个字符（阻塞模式）
 * @return 读取到的字符ASCII码
 */
int getch() {
    return getchar();
}

/**
 * 清屏并将光标移动到左上角
 * \033[2J: 清除整个屏幕
 * \033[H: 将光标移动到左上角(1,1)
 */
void clearScreen() {
    printf("\033[2J\033[H");
}

/**
 * 初始化游戏状态
 * - 清空游戏区域
 * - 设置随机数种子
 * - 生成当前和下一个方块
 * - 重置分数、行数、等级
 */
void initGame() {
    memset(board, 0, sizeof(board));     // 将游戏区域全部置0（清空）
    srand(time(NULL));                   // 使用当前时间作为随机数种子
    currentShape = rand() % 7;           // 随机生成当前方块（0-6）
    nextShape = rand() % 7;              // 随机生成下一个方块
    currentRotation = 0;                 // 初始旋转方向为0
    currentX = WIDTH / 2 - 2;            // 方块初始水平居中
    currentY = 0;                        // 方块初始在顶部
    score = 0;                           // 初始分数为0
    lines = 0;                           // 初始消除行数为0
    level = 1;                           // 初始等级为1
    gameOver = 0;                        // 游戏未结束
}

/**
 * 碰撞检测函数
 * 检查指定位置放置方块是否会与边界或已锁定方块发生碰撞
 * @param shape: 方块形状索引(0-6)
 * @param rot: 旋转方向(0-3)
 * @param x: 方块左上角X坐标
 * @param y: 方块左上角Y坐标
 * @return 1表示发生碰撞，0表示未碰撞
 */
int checkCollision(int shape, int rot, int x, int y) {
    for (int i = 0; i < BLOCK_SIZE; i++) {      // 遍历方块矩阵的行
        for (int j = 0; j < BLOCK_SIZE; j++) {  // 遍历方块矩阵的列
            if (shapes[shape][rot][i][j]) {     // 如果该位置有方块的格子
                int nx = x + j;                  // 计算在游戏区域中的X坐标
                int ny = y + i;                  // 计算在游戏区域中的Y坐标
                // 检查是否超出左右边界或底部
                if (nx < 0 || nx >= WIDTH || ny >= HEIGHT) return 1;
                // 检查是否与已锁定的方块重叠（ny >= 0表示在有效区域内）
                if (ny >= 0 && board[ny][nx]) return 1;
            }
        }
    }
    return 0;  // 未发生碰撞
}

/**
 * 锁定当前方块到游戏区域
 * 当方块无法继续下落时，将其格子写入board数组
 * board中存储的值是颜色索引（shape + 1，因为0表示空）
 */
void lockPiece() {
    for (int i = 0; i < BLOCK_SIZE; i++) {      // 遍历方块矩阵的行
        for (int j = 0; j < BLOCK_SIZE; j++) {  // 遍历方块矩阵的列
            if (shapes[currentShape][currentRotation][i][j]) {
                int y = currentY + i;           // 计算在游戏区域中的Y坐标
                int x = currentX + j;           // 计算在游戏区域中的X坐标
                // 将方块格子写入游戏区域（y >= 0防止写入屏幕上方）
                if (y >= 0) board[y][x] = currentShape + 1;
            }
        }
    }
}

/**
 * 清除已填满的行并计算分数
 * 从底部向上扫描，发现满行后删除该行，上方所有行下移
 * 根据一次清除的行数计算分数（连消奖励）
 */
void clearLines() {
    int linesCleared = 0;
    // 从底部向上扫描每一行
    for (int i = HEIGHT - 1; i >= 0; i--) {
        int full = 1;  // 假设当前行已满
        // 检查该行是否填满
        for (int j = 0; j < WIDTH; j++) {
            if (!board[i][j]) { full = 0; break; }  // 发现空格子，行未满
        }
        // 如果该行已满，删除该行
        if (full) {
            linesCleared++;
            // 将该行上方的所有行下移
            for (int k = i; k > 0; k--) {
                memcpy(board[k], board[k-1], sizeof(board[0]));
            }
            // 清空最顶行
            memset(board[0], 0, sizeof(board[0]));
            i++;  // 重新检查当前位置（因为上方行已下移）
        }
    }
    // 根据消除行数计算分数（倍数奖励）
    if (linesCleared == 1) score += 100 * level;      // 单消
    else if (linesCleared == 2) score += 300 * level; // 双消
    else if (linesCleared == 3) score += 500 * level; // 三消
    else if (linesCleared == 4) score += 800 * level; // 四消（Tetris）
    lines += linesCleared;           // 累计消除行数
    level = lines / 10 + 1;          // 每消除10行升一级
}

/**
 * 生成新方块
 * 将下一个方块设为当前方块，随机生成新的下一个方块
 * 重置位置和旋转状态，检查是否发生碰撞（顶部被堵则游戏结束）
 */
void spawnPiece() {
    currentShape = nextShape;            // 将预览的方块设为当前方块
    nextShape = rand() % 7;              // 随机生成新的下一个方块
    currentRotation = 0;                 // 重置旋转方向
    currentX = WIDTH / 2 - 2;            // 方块初始水平居中
    currentY = 0;                        // 方块初始在顶部
    // 检查新方块是否立即发生碰撞（顶部被堵）
    if (checkCollision(currentShape, currentRotation, currentX, currentY)) {
        gameOver = 1;  // 游戏结束
    }
}

/**
 * 旋转当前方块
 * 尝试将方块顺时针旋转90度，如果碰撞则取消旋转
 */
void rotatePiece() {
    int newRot = (currentRotation + 1) % 4;  // 计算下一个旋转方向（0-3循环）
    // 检查旋转后的位置是否合法，合法则执行旋转
    if (!checkCollision(currentShape, newRot, currentX, currentY)) {
        currentRotation = newRot;
    }
}

/**
 * 水平移动当前方块
 * @param dx: 移动距离（-1表示左移，1表示右移）
 */
void movePiece(int dx) {
    // 检查移动后的位置是否合法，合法则执行移动
    if (!checkCollision(currentShape, currentRotation, currentX + dx, currentY)) {
        currentX += dx;
    }
}

/**
 * 方块自然下落一格
 * 如果能下落则Y坐标加1，否则锁定方块并生成新方块
 */
void dropPiece() {
    // 检查下方是否有空间
    if (!checkCollision(currentShape, currentRotation, currentX, currentY + 1)) {
        currentY++;      // 下落一格
    } else {
        lockPiece();     // 锁定当前方块到游戏区域
        clearLines();    // 清除已填满的行
        spawnPiece();    // 生成新方块
    }
}

/**
 * 硬降（一键到底）
 * 方块立即落到最底部，每下落一格额外加2分
 */
void hardDrop() {
    // 持续下落直到发生碰撞
    while (!checkCollision(currentShape, currentRotation, currentX, currentY + 1)) {
        currentY++;
        score += 2;      // 硬降奖励分数
    }
    lockPiece();         // 锁定方块
    clearLines();        // 清除已填满的行
    spawnPiece();        // 生成新方块
}

/**
 * 绘制单个方块格子
 * @param colorIndex: 颜色索引（0表示空，1-7表示对应形状的颜色）
 */
void drawBlock(int colorIndex) {
    if (colorIndex == 0) {
        printf("  ");  // 空格子显示两个空格
    } else {
        // 使用ANSI颜色码绘制带颜色的方块[]，\033[0m重置颜色
        printf("%s[]\033[0m", colors[colorIndex - 1]);
    }
}

/**
 * 绘制游戏画面
 * 包括标题、下一个方块预览、分数信息、游戏区域边框和方块
 * 使用Unicode框线字符绘制边框
 */
void draw() {
    clearScreen();

    // 标题：粗体显示
    printf("\033[1m==== 俄罗斯方块 ====\033[0m\n\n");

    // 下一个方块预览区域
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

    // 显示分数、消除行数、等级
    printf("分数: %d\n", score);
    printf("行数: %d\n", lines);
    printf("等级: %d\n\n", level);

    // 游戏区域上边框：┌ ─ ┐
    printf("┌");
    for (int i = 0; i < WIDTH * 2; i++) printf("─");
    printf("┐\n");

    // 绘制游戏区域内的每一行（包含当前下落中的方块）
    for (int i = 0; i < HEIGHT; i++) {
        printf("│");  // 左边框
        for (int j = 0; j < WIDTH; j++) {
            int color = board[i][j];
            // 如果board中该位置为空，检查当前方块是否覆盖此位置
            for (int si = 0; si < BLOCK_SIZE && color == 0; si++) {
                for (int sj = 0; sj < BLOCK_SIZE; sj++) {
                    if (shapes[currentShape][currentRotation][si][sj]) {
                        // 如果当前方块的该格子与屏幕位置匹配
                        if (currentX + sj == j && currentY + si == i) {
                            color = currentShape + 1;
                        }
                    }
                }
            }
            drawBlock(color);
        }
        printf("│\n");  // 右边框
    }

    // 游戏区域下边框：└ ─ ┘
    printf("└");
    for (int i = 0; i < WIDTH * 2; i++) printf("─");
    printf("┘\n\n");

    // 操作说明
    printf("操作: A左 D右 W旋转 S加速 空格硬降 Q退出\n");
}

/**
 * 显示游戏结束画面
 * 使用Unicode双线框绘制结束提示框，显示最终分数和消除行数
 */
void showGameOver() {
    printf("\n\n");
    printf("╔══════════════════════╗\n");      // 上边框（双线）
    printf("║     游戏结束!        ║\n");        // 标题
    printf("║     最终分数: %d      ║\n", score); // 显示最终分数
    printf("║     消除行数: %d      ║\n", lines); // 显示消除行数
    printf("╚══════════════════════╝\n");      // 下边框（双线）
    printf("\n按任意键退出...\n");
    getch();  // 等待用户按键
}

/**
 * 主函数：游戏入口
 * 游戏循环逻辑：
 * 1. 初始化终端和游戏状态
 * 2. 每50ms执行一次循环
 * 3. 绘制画面 -> 处理输入 -> 自动下落
 * 4. 等级越高，下落速度越快
 * 5. 游戏结束后显示结算画面并恢复终端
 */
int main() {
    setupTerminal();   // 设置非阻塞输入模式
    initGame();        // 初始化游戏状态

    int dropCounter = 0;           // 下落计数器
    int dropSpeed = 30;            // 基础下落速度（循环次数间隔）

    // 游戏主循环
    while (!gameOver) {
        draw();                    // 绘制当前游戏画面

        // 键盘输入处理
        if (kbhit()) {
            char key = getch();    // 读取按键
            switch (key) {
                case 'a': case 'A': movePiece(-1); break;  // 左移
                case 'd': case 'D': movePiece(1); break;   // 右移
                case 'w': case 'W': rotatePiece(); break;  // 旋转
                case 's': case 'S': dropPiece(); score += 1; break;  // 软降（加速下落）
                case ' ': hardDrop(); break;               // 硬降（一键到底）
                case 'q': case 'Q':                        // 退出游戏
                    restoreTerminal();
                    return 0;
            }
        }

        // 自动下落逻辑
        dropCounter++;
        // 根据当前等级调整下落速度，等级越高下落越快
        if (dropCounter >= dropSpeed - (level - 1) * 2) {
            dropPiece();           // 方块自动下落一格
            dropCounter = 0;       // 重置计数器
        }

        usleep(50000);  // 50毫秒延迟，控制游戏帧率约20fps
    }

    // 游戏结束处理
    draw();                // 显示最终画面
    showGameOver();        // 显示游戏结束画面
    restoreTerminal();     // 恢复终端设置
    return 0;
}
