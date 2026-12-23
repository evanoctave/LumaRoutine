# Hints

## Hint 1

Do not start from the cold zones; start from the test binary. The sanitizer report has three
stacks: where the bad access happens, where the memory was released, and where it had been
obtained. Read all three and write one sentence that connects them.

## Hint 2

The scheduler has six tasks and they do run. Ask what each task works on. In gdb, stop in the
control function and compare `this` with the addresses of the zones the bank holds right now.
Look at `this->task_` while you are there.

## Hint 3

Why is four special? Find where that number appears. Then list everything in the program that
remembers *where* a zone lives, as opposed to which zone it is.

## Hint 4

The zone's constructor hands the scheduler a callable that refers to the zone being
constructed. The bank later relocates zones. Moving a zone transfers the task id, but think
about what the callable already stored in the scheduler still refers to. Either zones must
never change address, or whatever the callable refers to must not.
