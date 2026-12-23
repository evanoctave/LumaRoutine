# Used by `make gdb`. Start `make debug-server` in another terminal first.
set confirm off
target remote localhost:1234
break main
# Stop in the debugger at the moment something goes wrong, before the program exits.
break vApplicationStackOverflowHook
break vApplicationMallocFailedHook
break app_assert_failed
break board_panic
continue
