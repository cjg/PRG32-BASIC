' 12: Interactive keyboard input with INKEY
x = 152
y = 92
running = 1

WHILE running = 1
    CLS 0
    TEXT 8, 8, "WASD TO MOVE, Q TO QUIT", 15, 0
    RECT x, y, 16, 16, 11, 3

    k = INKEY
    IF k = "w" THEN y = y - 4
    IF k = "s" THEN y = y + 4
    IF k = "a" THEN x = x - 4
    IF k = "d" THEN x = x + 4
    IF k = "q" THEN running = 0
WEND
