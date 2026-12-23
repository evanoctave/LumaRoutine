# make test && gdb -x debug/native.gdb --args build/debug/{{project_slug}} -d build/debug/fake-leds-app -l demo -n 1 -p 1
set pagination off
break blink_run
run
backtrace
