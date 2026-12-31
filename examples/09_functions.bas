' 09: User-defined functions, local scope, SHARED, and recursion
score = 0

AddPoints(10)
PRINT "Score: " + STR(score)
PRINT "Clamp: " + STR(Clamp(150, 0, 100))
PRINT "Fact(5): " + STR(Fact(5))

FUNCTION AddPoints(pts)
    SHARED score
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

FUNCTION Fact(n)
    IF n <= 1 THEN
        RETURN 1
    END IF
    RETURN n * Fact(n - 1)
END FUNCTION
