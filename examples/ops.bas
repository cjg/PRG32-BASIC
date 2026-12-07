n = 1000
ops = 0
elapsed = 0

t0 = TICKS()
WHILE elapsed < 30000
    i = 0
    WHILE i < n
        i = i + 1
    END WHILE
    ops = ops + i + 4
    elapsed = TICKS() - t0
END WHILE

PRINT "Executed about ", ops, " integer operations in ", (elapsed / 1000.0), " seconds"
PRINT "Press a key to exit"
k = ""
WHILE k = ""
    k = INKEY
END WHILE

