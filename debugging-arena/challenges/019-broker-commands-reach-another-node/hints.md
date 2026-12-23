# Hints

## Hint 1
The wrong delivery at t=170 is a late symptom. Run `build/brokersim -d` and read the two tables
against each other. The broker has a rule about how many index entries a session may have.
Which line of the dump breaks it?

## Hint 2
The extra entry belongs to an address whose session had ended. There are two ways a session
ended in the replay or could have ended (orderly disconnect, keepalive timeout), and only one of
them misbehaves. In gdb, break on the function that removes an index entry and look at what it
is given and what it returns: `break broker_tick if now == 110`, `run`, `break index_remove`,
`continue`, `finish`.

## Hint 3
Compare the timeout path with `broker_disconnect()` statement by statement. Both call the same
two helpers. Ask of each helper what it reads from the session record, and what the other helper
does to that record.
