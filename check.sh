#!/bin/sh
# Build and run every Unicorn repro against one Unicorn build.
#   ./check.sh                     the installed unicorn (pkg-config)
#   ./check.sh SRC_DIR LIB_DIR     a source tree, e.g. a build of the dev branch
# Run it against the latest release AND the dev branch before writing "still broken".
cd "$(dirname "$0")" || exit 1
if [ $# -eq 2 ]; then
    flags="-I$1/include -L$2 -lunicorn -Wl,-rpath,$2"
else
    flags=$(pkg-config --cflags --libs unicorn) || exit 1
fi
tmp=$(mktemp -d) || exit 1
trap 'rm -rf "$tmp"' EXIT
for src in repro/unicorn_*.c; do
    name=$(basename "$src" .c)
    # shellcheck disable=SC2086
    if ! ${CC:-cc} -w -o "$tmp/$name" "$src" $flags; then
        echo "BUILD FAILED  $name"; continue
    fi
    "$tmp/$name" >"$tmp/out" 2>&1
    case $? in
        0) echo "not present   $name" ;;
        1) echo "PRESENT       $name" ;;
        *) echo "DID NOT RUN   $name"; cat "$tmp/out" ;;
    esac
done
