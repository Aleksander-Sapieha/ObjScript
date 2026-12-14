#!/bin/sh
set -eu

case "$1" in
    /*) runner=$1 ;;
    *) runner="$(pwd)/$1" ;;
esac
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT HUP INT TERM
mkdir "$work/tmp" "$work/scripts"
export TMPDIR="$work/tmp"

cat > "$work/scripts/message.h" <<'EOF'
#define MESSAGE "included"
EOF
cat > "$work/scripts/script.m" <<EOF
#!$runner
#include "message.h"
#include <stdio.h>
int main(int argc, char **argv) {
    printf("%s %s %s\n", MESSAGE, __FILE__, argc > 1 ? argv[1] : "");
    return 0;
}
EOF
chmod +x "$work/scripts/script.m"
result=$("$work/scripts/script.m" "argument with spaces")
[ "$result" = "included $work/scripts/script.m argument with spaces" ]

weird_source="$work/scripts/quote \" and backslash \\.m"
cp "$work/scripts/script.m" "$weird_source"
chmod +x "$weird_source"
result=$("$weird_source" unusual)
[ "$result" = "included $weird_source unusual" ]

sed '1c#!/usr/local/bin/objscript' "$work/scripts/script.m" > "$work/scripts/installed.m"
result=$("$runner" "$work/scripts/installed.m" "argument with spaces")
[ "$result" = "included $work/scripts/installed.m argument with spaces" ]

tail -n +2 "$work/scripts/script.m" > "$work/scripts/plain.m"
result=$("$runner" "$work/scripts/plain.m" plain)
[ "$result" = "included $work/scripts/plain.m plain" ]

cat > "$work/scripts/error.m" <<'EOF'
#!/usr/local/bin/objscript
int main(void) {
    return missing_symbol;
}
EOF
if "$runner" "$work/scripts/error.m" 2>"$work/error.log"; then
    echo "Expected compilation to fail" >&2
    exit 1
fi
grep -F "$work/scripts/error.m:3:" "$work/error.log" >/dev/null

cat > "$work/scripts/fail.m" <<EOF
#!$runner
int main(void) { return 7; }
EOF
chmod +x "$work/scripts/fail.m"
status=0
"$work/scripts/fail.m" || status=$?
[ "$status" -eq 7 ]

if [ -n "$(find "$TMPDIR" -mindepth 1 -print -quit)" ]; then
    echo "Temporary files were not removed" >&2
    exit 1
fi
echo "All runner tests passed."
