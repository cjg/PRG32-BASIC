f = OPEN("fpops.bas", "r")

cls

line_number = 1
WHILE NOT EOF(f)
    IF line_number % 10 = 0 THEN
        PRINT "-- PRESS A KEY TO CONTINUE --"
        k = ""
        WHILE k = ""
            k = INKEY
        WEND
    END IF
    line = READLINE(f)
    PRINT line_number, "|", line
    line_number = line_number + 1
WEND

CLOSE(f)


