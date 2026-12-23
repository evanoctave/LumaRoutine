# gdb commands for a debug build:  gdb -x debug.gdb --args build/debug/{{project_slug}} Ada
set pagination off
set print pretty on
set breakpoint pending on
break greeting::greet
run
backtrace
