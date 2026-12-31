#!/usr/bin/env bats

bats_require_minimum_version 1.5.0

ROOT="${BATS_TEST_DIRNAME}/.."
BIN="${ROOT}/build-host/prg32-basic"

run_bas() {
    run --separate-stderr timeout 2 "$BIN" --headless "$1"
}

@test "examples/hello.bas prints Hello World" {
    run_bas "${ROOT}/examples/hello.bas"
    [ "$status" -eq 0 ]
    [ "$output" = "Hello World" ]
}

@test "examples/sum.bas prints 3" {
    run_bas "${ROOT}/examples/sum.bas"
    [ "$status" -eq 0 ]
    [ "$output" = "3" ]
}

@test "examples/math.bas prints arithmetic results" {
    run_bas "${ROOT}/examples/math.bas"
    [ "$status" -eq 0 ]
    [ "$output" = $'2\n0\n4\n3\n1' ]
}

@test "examples/precedence.bas respects operator precedence" {
    run_bas "${ROOT}/examples/precedence.bas"
    [ "$status" -eq 0 ]
    [ "$output" = $'7\n9' ]
}

@test "examples/while.bas sums 1..100" {
    run_bas "${ROOT}/examples/while.bas"
    [ "$status" -eq 0 ]
    [ "$output" = "5050" ]
}

@test "examples/val.bas parses integer and real strings" {
    run_bas "${ROOT}/examples/val.bas"
    [ "$status" -eq 0 ]
    [[ "${lines[0]}" = "1" ]]
    [[ "${lines[1]}" = 2.3* ]]
    [[ "${lines[2]}" = 3.3* ]]
}

@test "examples/synerr.bas fails with syntax error" {
    run_bas "${ROOT}/examples/synerr.bas"
    [ "$status" -ne 0 ]
    [[ "$stderr" == *"SYNTAX ERROR"* ]]
}

@test "examples/diverr.bas fails with division by zero" {
    run_bas "${ROOT}/examples/diverr.bas"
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
    [ "$output" = $'PRINT "Hello World"\n0\n0' ]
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
