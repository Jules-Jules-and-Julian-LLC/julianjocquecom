#!/bin/bash
# prints the call stack of a crash:  ./dbg.sh <scenario args>
timeout 60 gdb -batch -ex "set pagination off" -ex run -ex "bt 12" -ex "x/3i \$pc" --args "$(dirname "$0")/build/arrow" "$@" 2>&1 | grep -v "^\[Thread\|^Using\|^$" | tail -${N:-18}
