x = "hello"
y = "world"
i = 0
j = 0

while j < 100000
while i < 1
    i = i + 1
    z = x + " " + y
end while
j = j + 1
PRINT "After ", (j * 10000), " ops"
END WHILE
