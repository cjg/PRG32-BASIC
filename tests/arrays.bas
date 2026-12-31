' 1D DIM arrays: zero-init, int & expression indexing, string elements
DIM nums(4)
PRINT nums(0)
nums(0) = 10
nums(1 + 2) = 40
PRINT nums(0) + nums(3)

DIM names(2)
names(0) = "ONE"
names(0) = "TWO"
names(1) = "THREE"
PRINT names(0) + "-" + names(1)
