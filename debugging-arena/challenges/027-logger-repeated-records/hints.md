# Hints: The log with records nobody sampled

## Hint 1

`count` is unsigned. What single operation produces 18446744073709551615, and what would have
to be true just before it? Note also which tool will *not* help much here: try `make TSAN=1`
and see what it has to say about memory accesses.

## Hint 2

Ask gdb to stop at the moment the impossible thing is about to happen: a breakpoint on the line
in `bq_pop` that copies a block out of the queue, with the condition `q->count == 0`. Then look
at how this thread got to that line.

## Hint 3

The thread tested the queue, went to sleep and woke up. How many threads were woken by one
submitted block, and how many blocks were there for them?

## Hint 4

Read the RETURN VALUE and description of `pthread_cond_wait` in the manual page: what does a
return from it guarantee about the condition you were waiting for? Compare the two places in
`src/blockq.c` that wait.
