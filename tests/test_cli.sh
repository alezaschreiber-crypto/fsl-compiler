#!/bin/sh
# Runs the real fslc program and checks its exit code and error message.
# There is at least one case for every kind of error it can report so far.
# Usage: tests/test_cli.sh path/to/fslc

fslc=$1
dir=$(mktemp -d) || exit 1
trap 'rm -rf "$dir"' EXIT
checks=0
failed=0

# check NAME EXPECTED_CODE EXPECTED_TEXT ARGUMENTS...
# Runs fslc and compares its exit code and printed text.
check() {
    name=$1; code=$2; text=$3
    shift 3
    output=$("$fslc" "$@" 2>&1)
    actual=$?
    checks=$((checks + 1))
    case $output in
        *"$text"*) found=yes ;;
        *)         found=no ;;
    esac
    if [ "$actual" -ne "$code" ] || [ "$found" = no ]; then
        failed=$((failed + 1))
        echo "  FAIL $name: expected exit $code and \"$text\""
        echo "       got exit $actual and \"$output\""
    fi
}

# check_source NAME EXPECTED_CODE EXPECTED_TEXT PROGRAM
# Writes PROGRAM after a `machine t` line, then checks it.
check_source() {
    printf 'machine t\n%s\n' "$4" > "$dir/program.fsl"
    check "$1" "$2" "$3" "$dir/program.fsl"
}

# check_file NAME FILE EXPECTED
# Compares the contents of a file that fslc wrote.
check_file() {
    checks=$((checks + 1))
    if [ ! -f "$dir/$2" ] || [ "$(cat "$dir/$2")" != "$3" ]; then
        failed=$((failed + 1))
        echo "  FAIL $1: $2 is missing or has the wrong contents"
    fi
}

# check_no_output WHEN
# Checks that the source file is the only file in the directory.
check_no_output() {
    checks=$((checks + 1))
    if [ "$(ls "$dir")" != "program.fsl" ]; then
        failed=$((failed + 1))
        echo "  FAIL output files were left behind $1"
    fi
}

echo "running command line tests"

# usage and file errors
check "no arguments" 64 "Usage:"
check "unknown option" 64 "Usage:" --wrong file.fsl
check "missing file" 74 "cannot read" "$dir/missing.fsl"

# programs that work
check_source "valid program" 0 "compiled machine 't'" 'reg x : 0..1 = 0
on c { x = 1 }
run "c"'
check_file "definition file" t.fsm '0:c>1
1:c>1'
check_file "inputs file" t.inputs 'c'
check_file "map file" t.map '0 x=0
1 x=1'
check_file "dot file" t.dot 'digraph "t" {
  0 [label="0\nx=0"];
  1 [label="1\nx=1"];
  0 -> 1 [label="c"];
  1 -> 1 [label="c"];
}'
check_source "repeat in the run line" 0 "compiled machine 't'" \
    'run "c" repeat 2 { "cp" } "p"'
check_file "repeated inputs" t.inputs 'c
c
p
c
p
p'
check_source "match register" 0 "compiled machine 't'" \
    'match code /.*ab/
run "xab"
assert final code'
check_file "match in the map file" t.map '0 code=false
1 code=false
2 code=true'
check_source "assert is true" 0 "compiled machine 't'" \
    'reg x : 0..3 = 0
on a { x = x + 1 }
run "aa"
assert final x == 2'
rm -f "$dir/t.fsm" "$dir/t.inputs" "$dir/t.map" "$dir/t.dot"
check "ast option" 0 "machine t" --ast "$dir/program.fsl"
check "tokens option" 0 "MACHINE" --tokens "$dir/program.fsl"

# errors in the FSL program
check_source "syntax error" 65 "line 2: Expect ':'" 'reg x bool = true'
check_source "undeclared register" 65 "line 2: Register 'y' is not declared" \
    'on c { y = 1 }'
check_source "register declared twice" 65 "line 3: Register 'x' is already" \
    'reg x : 0..1 = 0
reg x : 0..1 = 0'
check_source "initial value outside range" 65 "line 2: Initial value 9" \
    'reg x : 0..3 = 9'
check_source "initial value of wrong type" 65 "line 2: Expect a number" \
    'reg x : 0..3 = true'
check_source "assigned value of wrong type" 65 "line 3: Cannot assign a bool" \
    'reg x : 0..3 = 0
on c { x = true }'
check_source "handler for uppercase letter" 65 "line 2: Handler input 'Z'" \
    'on Z { }'
check_source "two handlers for a letter" 65 "line 3: Input 'c' already" \
    'on c { }
on c { }'
check_source "bad run string" 65 "line 2: Run string" 'run "A"'
check_source "bad match pattern" 65 "line 2: Bad pattern for 'm': A '(' has" \
    'match m /(a/'
check_source "run line too long" 65 "line 2: The run line has more than" \
    'run repeat 1000 { repeat 1001 { "a" } }'
check_source "assert without run" 65 "line 2: 'assert' needs a 'run'" \
    'assert final true'
check_source "assert is false" 65 \
    "line 5: This assert is false. The run ends in state 2 x=2" \
    'reg x : 0..3 = 0
on a { x = x + 1 }
run "aa"
assert final x == 1'
check_source "too many transitions" 65 "needs more than 100 transitions" \
    'reg x : 0..100 = 0
on a { x = x + 1 }'

check_no_output "after errors in the FSL program"

# the last file cannot be created, because a directory has its name
mkdir "$dir/t.dot"
check_source "cannot create output" 73 "Cannot write the output files" \
    'on c { }'
rmdir "$dir/t.dot"
check_no_output "after a file could not be created"

# every write fails, because files may not grow larger than 0 bytes
real_fslc=$fslc
limited_fslc() {
    (trap '' XFSZ; ulimit -f 0; "$real_fslc" "$@")
}
fslc=limited_fslc
check "cannot write output" 73 "Cannot write the output files" \
    "$dir/program.fsl"
fslc=$real_fslc
check_no_output "after a write failed"

echo "$checks command line checks, $failed failed"
[ "$failed" -eq 0 ]
