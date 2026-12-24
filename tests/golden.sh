set -u

mode="${1:-check}"
binary="${BMINOR:-./build/bminor}"
output_dir="examples/output"
kinds="tokens errors ast typed symbols ansi html check json"

if [ "$mode" != "check" ] && [ "$mode" != "update" ]; then
    echo "usage: bash tests/golden.sh [check|update]" >&2
    exit 2
fi
if [ ! -x "$binary" ]; then
    echo "golden: $binary was not found, build it with make first" >&2
    exit 2
fi

work_dir="$(mktemp -d)"
trap 'rm -rf "$work_dir"' EXIT

checked=0
failed=0

generate() {
    local source="$1"
    local base="$2"
    "$binary" --tokens "$source" > "$work_dir/$base.tokens" 2> "$work_dir/$base.errors"
    echo "exit status $?" >> "$work_dir/$base.errors"
    "$binary" --ast "$source" > "$work_dir/$base.ast" 2> /dev/null
    "$binary" --typed-ast "$source" > "$work_dir/$base.typed" 2> /dev/null
    "$binary" --symbols "$source" > "$work_dir/$base.symbols" 2> /dev/null
    "$binary" --ansi "$source" > "$work_dir/$base.ansi" 2> /dev/null
    "$binary" --html "$work_dir/$base.html" "$source" 2> /dev/null
    "$binary" --check "$source" > "$work_dir/$base.check" 2> /dev/null
    "$binary" --json "$source" > "$work_dir/$base.json" 2> /dev/null
}

compare() {
    local name="$1"
    local expected="$output_dir/$name"
    checked=$((checked + 1))
    if [ "$mode" = "update" ]; then
        mkdir -p "$(dirname "$expected")"
        cp "$work_dir/$name" "$expected"
    elif [ ! -f "$expected" ]; then
        echo "FAIL $expected is missing"
        failed=$((failed + 1))
    elif ! cmp -s "$work_dir/$name" "$expected"; then
        echo "FAIL $expected differs from the current output"
        diff -u "$expected" "$work_dir/$name" | head -n 20
        failed=$((failed + 1))
    fi
}

check_positions() {
    local option="$1"
    local folder="$2"
    local programs="$3"
    mkdir -p "$work_dir/$folder"
    while read -r name file position; do
        local source="$programs/$file"
        if ! "$binary" "--$option" "$position" "$source" > "$work_dir/$folder/$name.$option" 2>&1; then
            echo "FAIL $source at $position did not end with exit status 0"
            failed=$((failed + 1))
        fi
        "$binary" "--$option" "$position" --json "$source" > "$work_dir/$folder/$name.json" 2>&1
        compare "$folder/$name.$option"
        compare "$folder/$name.json"
    done < "examples/$folder/cases.txt"
}

if [ "$mode" = "update" ]; then
    rm -rf "$output_dir"
fi

for source in examples/valid/*.bminor examples/invalid/*.bminor; do
    group="$(basename "$(dirname "$source")")"
    name="$(basename "$source" .bminor)"
    base="$group/$name"
    mkdir -p "$work_dir/$group"
    generate "$source" "$base"

    expected_status="exit status 0"
    if [ "$group" = "invalid" ]; then
        expected_status="exit status 1"
    fi
    actual_status="$(tail -n 1 "$work_dir/$base.errors")"
    if [ "$actual_status" != "$expected_status" ]; then
        echo "FAIL $source ended with $actual_status but $expected_status was expected"
        failed=$((failed + 1))
    fi

    for kind in $kinds; do
        compare "$base.$kind"
    done
done

check_positions complete completion examples/completion
check_positions hover hover examples

if [ "$mode" = "update" ]; then
    echo "golden: wrote $checked files to $output_dir"
else
    echo "golden: $checked outputs checked and $failed failed"
fi
[ "$failed" -eq 0 ]
