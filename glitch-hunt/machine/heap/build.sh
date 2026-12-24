#!/bin/sh
# Builds the search tools into build/ (needs only gcc). Everything else (tables, validation) is described in README.md.
cd "$(dirname "$0")" && mkdir -p build && gcc -O2 -w -o build/holes src/holes.c && gcc -O2 -w -o build/search src/search.c && echo "built build/holes build/search"
