# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project Overview

这是一个用 C 语言编写的终端俄罗斯方块游戏。使用 ANSI 转义序列实现彩色输出，使用 termios 实现非阻塞键盘输入。

## Build Commands

```bash
# 编译游戏
gcc tetris.c -o tetris

# 运行游戏
./tetris
```

## Architecture

### 核心数据结构

**方块形状定义** (`shapes[7][4][4][4]`):
- 7 种形状 (I, O, T, S, Z, J, L)
- 4 种旋转方向 (0°, 90°, 180°, 270°)
- 每种形状用 4x4 矩阵表示

**游戏区域** (`board[HEIGHT][WIDTH]`):
- 10x20 的二维数组
- 0 表示空，1-7 表示对应颜色的已锁定方块

**游戏状态变量**:
- `currentShape/nextShape`: 当前和下一个方块索引 (0-6)
- `currentRotation`: 当前旋转方向 (0-3)
- `currentX/currentY`: 方块在游戏区域的坐标（左上角）

### 终端控制

使用 `termios` 设置非规范模式（非阻塞输入），在 `setupTerminal()` 中配置，在 `restoreTerminal()` 中恢复。程序退出时必须调用 `restoreTerminal()` 以避免终端状态异常。

### 游戏循环

主循环在 `main()` 中，每 50ms 执行一次：
1. 调用 `draw()` 绘制画面
2. 使用 `kbhit()` 检测并处理键盘输入
3. 根据等级自动下落（`dropSpeed - (level - 1) * 2` 控制速度）

### 碰撞检测

`checkCollision(shape, rot, x, y)` 检查指定位置是否合法：
- 检查是否超出左右边界或底部
- 检查是否与 `board` 中已锁定的方块重叠

### 控制方式

- `A/D`: 左右移动
- `W`: 旋转
- `S`: 加速下落（软降）
- `空格`: 硬降（一键到底）
- `Q`: 退出

### 计分系统

- 单消: 100 × 等级
- 双消: 300 × 等级
- 三消: 500 × 等级
- 四消: 800 × 等级
- 硬降: 每格 +2 分
- 软降: 每格 +1 分

等级每消除 10 行提升 1 级，影响自动下落速度。
