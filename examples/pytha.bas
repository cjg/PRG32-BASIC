PRINT "Computes the length of the hypotenuse (c) of a right triangle, given the length of the other two sides (a and b)"
a = 0
WHILE a <= 0
    INPUT "Enter the length of a:", a
    a = VAL(a)
END WHILE
b = 0
WHILE b <= 0
    INPUT "Enter the length of b:", b
    b = VAL(b)
END WHILE

c = SQR(a * a + b * b)
PRINT ""
PRINT "The length of the hypotenuse c is ", c
