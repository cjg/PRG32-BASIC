' FUNCTION, SHARED, RETURN, recursion, mutual recursion, strings
score = 0
i = 99

AddPoints(10)
IF score = 20 AND i = 99 THEN PRINT "SHARED+LOCAL:PASS"

PRINT Clamp(150, 0, 100)
PRINT Clamp(-5, 0, 100)
PRINT Clamp(42, 0, 100)
PRINT Fact(5)
PRINT Add(Fact(3), Clamp(150, 0, 10))
PRINT IsEven(6)
PRINT IsOdd(6)
PRINT Greet("PRG32")
PRINT BareReturn()

FUNCTION AddPoints(pts)
    SHARED score
    i = 1
    bonus = pts * 2
    score = score + bonus
END FUNCTION

FUNCTION Clamp(v, lo, hi)
    IF v < lo THEN
        RETURN lo
    END IF
    IF v > hi THEN
        RETURN hi
    END IF
    RETURN v
END FUNCTION

FUNCTION Add(a, b)
    RETURN a + b
END FUNCTION

FUNCTION Fact(n)
    IF n <= 1 THEN
        RETURN 1
    END IF
    RETURN n * Fact(n - 1)
END FUNCTION

FUNCTION IsEven(n)
    IF n = 0 THEN
        RETURN 1
    END IF
    RETURN IsOdd(n - 1)
END FUNCTION

FUNCTION IsOdd(n)
    IF n = 0 THEN
        RETURN 0
    END IF
    RETURN IsEven(n - 1)
END FUNCTION

FUNCTION Greet(name)
    RETURN "HELLO " + name
END FUNCTION

FUNCTION BareReturn()
    x = 123
END FUNCTION
