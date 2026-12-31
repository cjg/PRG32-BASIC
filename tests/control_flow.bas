' IF / ELSE IF / ELSE, single-line IF, and nested WHILE loops
x = 2
IF x = 1 THEN
    PRINT "ONE"
ELSE IF x = 2 THEN
    PRINT "TWO"
ELSE
    PRINT "OTHER"
END IF

IF 1 = 1 THEN PRINT "INLINE:PASS" ELSE PRINT "INLINE:FAIL"

total = 0
i = 1
WHILE i <= 3
    j = 1
    WHILE j <= 2
        total = total + 1
        j = j + 1
    WEND
    i = i + 1
WEND
PRINT total
