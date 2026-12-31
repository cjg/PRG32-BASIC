' 04: Conditionals (IF / ELSE IF / ELSE) and logical operators
score = 85

IF score >= 90 THEN
    PRINT "Grade: A"
ELSE IF score >= 80 THEN
    PRINT "Grade: B"
ELSE
    PRINT "Grade: C or below"
END IF

IF score >= 60 AND NOT (score = 100) THEN
    PRINT "Passed"
END IF
