f = OPEN("cls.bas", "r")

cls

line_number = 1
WHILE NOT EOF(f)
    line = READLINE(f)
    PRINT line_number, "|", line
    line_number = line_number + 1
END WHILE

CLOSE(f)


