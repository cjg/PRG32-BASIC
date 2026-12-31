' Integers, reals, strings, arithmetic, comparisons, and short-circuit logic
a = 10
b = 3
PRINT a + b
PRINT a - b
PRINT a * b
PRINT a / b
PRINT a % b

r = 2.5
PRINT r * 2
PRINT "A" + "B"

IF 2 = 2 AND 2 <> 3 AND 1 < 2 AND 2 > 1 AND 2 <= 2 AND 2 >= 2 THEN
    PRINT "CMP:PASS"
END IF

IF (0 AND (1 / 0)) = 0 AND (1 OR (1 / 0)) = 1 AND NOT 0 = 1 AND NOT 5 = 0 THEN
    PRINT "LOGIC:PASS"
END IF
