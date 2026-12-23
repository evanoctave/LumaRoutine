#!/bin/sh
# solutions/ex08/decisions.sh - print what make decides in each scenario of exercise 8.
#
# "make -n" prints the commands without running them; "-W FILE" plans as if FILE had just
# been modified. Together they answer "what would make do if I touched FILE?" without
# depending on file-system timestamp resolution.
set -eu
cd "$(dirname "$0")"
unset MAKEFLAGS MFLAGS MAKELEVEL

make -s clean
make -s

echo "(a) nothing changed:"
make -n | sed -e 's/^/      /'
echo "(b) sensor.h edited:"
make -n -W sensor.h | sed -e 's/^/      /'
echo "(c) filter.h edited:"
make -n -W filter.h | sed -e 's/^/      /'
echo "(d) filter.c edited:"
make -n -W filter.c | sed -e 's/^/      /'
echo "(e) sensor.o deleted:"
rm -f sensor.o
make -n | sed -e 's/^/      /'
make -s
echo "(f) Makefile edited (flags changed):"
make -n -W Makefile | sed -e 's/^/      /'
echo "(g) a file named 'clean' exists, then 'make clean':"
: > clean
make clean | sed -e 's/^/      /'
rm -f clean
make -s clean
