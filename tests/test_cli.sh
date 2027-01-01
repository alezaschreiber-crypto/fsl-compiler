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
check "source with the wrong extension" 64 "must be a .fsl file" "$dir/t.fsm"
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
check_source "undeclared register in a condition" 65 \
    "line 3: Register 'y' is not declared" 'on c {
  if y == 1 { }
}'
check_source "undeclared register in an assert" 65 \
    "line 3: Register 'y' is not declared" 'run "a"
assert final y == 1'
check_source "match and reg with the same name" 65 \
    "line 3: Register 'x' is already" 'reg x : 0..1 = 0
match x /a/'
check_source "register declared twice" 65 "line 3: Register 'x' is already" \
    'reg x : 0..1 = 0
reg x : 0..1 = 0'
check_source "initial value outside range" 65 "line 2: Initial value 9" \
    'reg x : 0..3 = 9'
check_source "initial value of wrong type" 65 "line 2: Expect a number" \
    'reg x : 0..3 = true'
check_source "initial value of wrong type for a bool" 65 \
    "line 2: Expect 'true' or 'false'" 'reg x : bool = 1'
check_source "backwards range" 65 "line 2: Range 3..1" 'reg x : 3..1 = 2'
check_source "number assigned to a bool" 65 \
    "line 3: Cannot assign a number" 'reg x : bool = true
on c { x = 1 }'
check_source "arithmetic on a bool" 65 "line 3: '+' needs a number" \
    'reg x : bool = true
on c { x = x + 1 }'
check_source "number as a condition" 65 "line 3: 'if' needs a bool" \
    'reg x : 0..1 = 0
on c { if x { } }'
check_source "assignment to a match register" 65 "line 3: Cannot assign to" \
    'match m /a/
on a { m = true }'
check_source "assigned value of wrong type" 65 "line 3: Cannot assign a bool" \
    'reg x : 0..3 = 0
on c { x = true }'
check_source "handler for uppercase letter" 65 "line 2: Handler input 'Z'" \
    'on Z { }'
check_source "handler for a digit" 65 "line 2: Handler input '5'" 'on 5 { }'
check_source "handler for a word" 65 "line 2: Handler input 'ab'" 'on ab { }'
check_source "two handlers for a letter" 65 "line 3: Input 'c' already" \
    'on c { }
on c { }'
check_source "bad run string" 65 "line 2: Run string" 'run "A"'
check_source "bad match pattern" 65 "line 2: Bad pattern for 'm': A '(' has" \
    'match m /(a/'
check_source "missing match pattern" 65 "line 2: Expect '/' to start" 'match m'
check_source "two run lines" 65 "line 3: Only one 'run' line" 'run "a"
run "b"'
check_source "run line too long" 65 "line 2: The run line has more than" \
    'run repeat 1000 { repeat 1001 { "a" } }'
check_source "assert without run" 65 "line 2: 'assert' needs a 'run'" \
    'assert final true'
check_source "assert of a number" 65 "line 4: 'assert' needs a bool" \
    'reg x : 0..1 = 0
run "a"
assert final x'
check_source "assert is false" 65 \
    "line 5: This assert is false. The run ends in state 2 x=2" \
    'reg x : 0..3 = 0
on a { x = x + 1 }
run "aa"
assert final x == 1'
check_source "too many transitions" 65 "needs more than 100 transitions" \
    'reg x : 0..100 = 0
on a { x = x + 1 }'

# programs without the `machine` line that check_source adds
printf 'reg x : 0..1 = 0\n' > "$dir/program.fsl"
check "missing machine line" 65 "line 1: Program must start with 'machine" \
    "$dir/program.fsl"
printf '' > "$dir/program.fsl"
check "empty file" 65 "line 1: Program must start" "$dir/program.fsl"

printf 'machine t\n\000this is ignored' > "$dir/program.fsl"
check "NUL byte in the file" 65 "contains a NUL byte" "$dir/program.fsl"

check_no_output "after errors in the FSL program"

# an error must not change the files from an earlier compile either
check_source "first version" 0 "compiled" 'run "a"'
check_source "second version has an error" 65 "line 2: Run string" 'run "B"'
check_file "old inputs are still there" t.inputs 'a'
rm -f "$dir/t.fsm" "$dir/t.inputs" "$dir/t.map" "$dir/t.dot"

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

# the same for text that is printed into a file
for option in --ast --tokens; do
    checks=$((checks + 1))
    limited_fslc $option "$dir/program.fsl" > "$dir/out.txt" 2> /dev/null
    actual=$?
    if [ "$actual" -ne 73 ]; then
        failed=$((failed + 1))
        echo "  FAIL $option to a full disk: expected exit 73, got $actual"
    fi
done
rm -f "$dir/out.txt"

echo "$checks command line checks, $failed failed"
[ "$failed" -eq 0 ]
