start = TICKS()
PRINT fibonacci(25)
PRINT "Time taken: ", TICKS() - start

start = TICKS()
PRINT tail_fibonacci(25, 0, 1)
PRINT "Time taken: ", TICKS() - start

WHILE INKEY = ""
WEND

FUNCTION fibonacci(x)
    IF x <= 1 THEN RETURN x
    RETURN fibonacci(x - 1) + fibonacci(x - 2)
END FUNCTION

FUNCTION tail_fibonacci(n, a, b)
    IF n = 0 THEN RETURN a
    IF n = 1 THEN return b
    RETURN tail_fibonacci(n - 1, b, a + b)
END FUNCTION