#!/usr/bin/env bats

bats_require_minimum_version 1.5.0

ROOT="${BATS_TEST_DIRNAME}/.."
BIN="${ROOT}/build-host/prg32-basic"

run_bas() {
    run --separate-stderr timeout 2 "$BIN" --headless "$1"
}

@test "examples/01_hello.bas prints Hello World" {
    run_bas "${ROOT}/examples/01_hello.bas"
    [ "$status" -eq 0 ]
    [ "$output" = "Hello World" ]
}

@test "examples/02_variables_math.bas prints arithmetic and precedence" {
    run_bas "${ROOT}/examples/02_variables_math.bas"
    [ "$status" -eq 0 ]
    [ "$output" = $'13\n7\n30\n3\n1\n7\n9\n6.2832' ]
}

@test "examples/04_conditions.bas branches with ELSE IF and logic" {
    run_bas "${ROOT}/examples/04_conditions.bas"
    [ "$status" -eq 0 ]
    [ "$output" = $'Grade: B\nPassed' ]
}

@test "examples/05_loops.bas sums 1..100" {
    run_bas "${ROOT}/examples/05_loops.bas"
    [ "$status" -eq 0 ]
    [ "$output" = "5050" ]
}

@test "examples/06_arrays.bas sums DIM array" {
    run_bas "${ROOT}/examples/06_arrays.bas"
    [ "$status" -eq 0 ]
    [ "$output" = "85" ]
}

@test "examples/07_strings.bas converts ASC, STR, VAL" {
    run_bas "${ROOT}/examples/07_strings.bas"
    [ "$status" -eq 0 ]
    [[ "${lines[0]}" = "Code of A: 65" ]]
    [[ "${lines[1]}" = 14.5* ]]
}

@test "examples/09_functions.bas demonstrates FUNCTION, SHARED, recursion" {
    run_bas "${ROOT}/examples/09_functions.bas"
    [ "$status" -eq 0 ]
    [ "$output" = $'Score: 20\nClamp: 100\nFact(5): 120' ]
}

@test "synerr.bas fails with syntax error" {
    run_bas "${BATS_TEST_DIRNAME}/synerr.bas"
    [ "$status" -ne 0 ]
    [[ "$stderr" == *"SYNTAX ERROR"* ]]
}

@test "diverr.bas fails with division by zero" {
    run_bas "${BATS_TEST_DIRNAME}/diverr.bas"
    [ "$status" -ne 0 ]
    [[ "$stderr" == *"DIVISION BY 0"* ]]
}

@test "types_ops: ints, reals, strings, comparisons, short-circuit logic" {
    run_bas "${BATS_TEST_DIRNAME}/types_ops.bas"
    [ "$status" -eq 0 ]
    [ "$output" = $'13\n7\n30\n3\n1\n5.0000\nAB\nCMP:PASS\nLOGIC:PASS' ]
}

@test "control_flow: IF/ELSE IF/ELSE, inline IF, nested WHILE" {
    run_bas "${BATS_TEST_DIRNAME}/control_flow.bas"
    [ "$status" -eq 0 ]
    [ "$output" = $'TWO\nINLINE:PASS\n6' ]
}

@test "arrays: 1D DIM, expression indexing, string elements" {
    run_bas "${BATS_TEST_DIRNAME}/arrays.bas"
    [ "$status" -eq 0 ]
    [ "$output" = $'0\n50\nTWO-THREE' ]
}

@test "array_oob: fails on out-of-bounds index" {
    run_bas "${BATS_TEST_DIRNAME}/array_oob.bas"
    [ "$status" -ne 0 ]
    [[ "$stderr" == *"INDEX OUT OF BOUND"* ]]
}

@test "builtins: math, string conversion, RND, TICKS" {
    run_bas "${BATS_TEST_DIRNAME}/builtins.bas"
    [ "$status" -eq 0 ]
    [ "$output" = $'7\n3\n3.0000\n1\n1\n65\n42\n15\nRND:PASS\nTICKS:PASS' ]
}

@test "files: OPEN, READLINE, EOF, CLOSE" {
    cd "$ROOT"
    run_bas "${BATS_TEST_DIRNAME}/files.bas"
    [ "$status" -eq 0 ]
    [ "$output" = $'\x27 01: Hello World and comments\n0\n0' ]
}

@test "functions: SHARED, locals, RETURN, recursion, mutual recursion, strings" {
    run_bas "${BATS_TEST_DIRNAME}/functions.bas"
    [ "$status" -eq 0 ]
    [ "$output" = $'SHARED+LOCAL:PASS\n100\n0\n42\n120\n16\n1\n0\nHELLO PRG32\n0' ]
}

@test "func_err_after: rejects statements after FUNCTION" {
    run_bas "${BATS_TEST_DIRNAME}/func_err_after.bas"
    [ "$status" -ne 0 ]
    [[ "$stderr" == *"STATEMENTS NOT ALLOWED AFTER FUNCTION"* ]]
}

@test "func_err_argc: rejects wrong argument count" {
    run_bas "${BATS_TEST_DIRNAME}/func_err_argc.bas"
    [ "$status" -ne 0 ]
    [[ "$stderr" == *"ARG COUNT MISMATCH"* ]]
}

@test "func_err_ret: rejects RETURN outside FUNCTION" {
    run_bas "${BATS_TEST_DIRNAME}/func_err_ret.bas"
    [ "$status" -ne 0 ]
    [[ "$stderr" == *"RETURN OUTSIDE FUNCTION"* ]]
}
