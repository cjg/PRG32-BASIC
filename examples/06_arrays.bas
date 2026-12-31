' 06: 1D arrays with DIM
DIM scores(4)
scores(0) = 12
scores(1) = 25
scores(2) = 18
scores(3) = 30

total = 0
i = 0
WHILE i < 4
    total = total + scores(i)
    i = i + 1
WEND

PRINT total
