' 10: Reading a file line by line
fd = OPEN("examples/01_hello.bas", "r")
IF fd >= 0 THEN
    WHILE EOF(fd) = 0
        ln = READLINE(fd)
        PRINT ln
    WEND
    CLOSE(fd)
END IF
