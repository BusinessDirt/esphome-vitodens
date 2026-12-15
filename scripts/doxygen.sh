#!/bin/sh
set -eu

usage() {
    cat <<'HELP'
Usage: ./scripts/doxygen.sh [-q | -v] [--check]
  -q, --quiet    Print only warnings and errors.
  -v, --verbose  Show Doxygen progress.
      --check    Validate public and private documentation in a temporary directory.
  -h, --help     Show this help.
HELP
}

mode=normal
check=no
for arg in "$@"; do
    case "$arg" in
        -q|--quiet) mode=quiet ;;
        -v|--verbose) mode=verbose ;;
        --check) check=yes ;;
        -h|--help) usage; exit 0 ;;
        *) usage >&2; exit 2 ;;
    esac
done

cd "$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"
if ! command -v doxygen >/dev/null 2>&1; then
    echo "Install Doxygen before building the API reference." >&2
    exit 127
fi

if [ "$check" = yes ]; then
    tmp=$(mktemp -d)
    trap 'rm -rf "$tmp"' EXIT
else
    mkdir -p build/doxygen
fi

{
    echo '@INCLUDE = Doxyfile'
    printf 'PROJECT_NUMBER = "%s"\n' "$(cat VERSION)"
    if [ "$mode" = verbose ]; then
        echo 'QUIET = NO'
    fi
    if [ "$check" = yes ]; then
        printf 'OUTPUT_DIRECTORY = "%s"\n' "$tmp"
        echo 'EXTRACT_PRIVATE = YES'
        echo 'EXCLUDE ='
    fi
} | doxygen -

if [ "$mode" != quiet ]; then
    if [ "$check" = yes ]; then
        echo "Documentation checks passed."
    else
        echo "Open build/doxygen/html/index.html"
    fi
fi
