' File I/O: OPEN, READLINE, EOF, CLOSE
fd = OPEN("examples/hello.bas", "r")
IF fd >= 0 THEN
    ln = READLINE(fd)
    PRINT ln
    PRINT EOF(fd)
    c = CLOSE(fd)
    PRINT c
END IF
