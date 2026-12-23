# Hints — dbg-018

Open one hint at a time.

## Hint 1

Put the wrong section name next to the line it was stored for:

    line  8  [ost ]  host      = broker.example.com
    line 10  [lien]  client_id = "hub-rack3"

and next to the header that should have applied (`[mqtt]`, four characters, starting at
column 1 of its line). The garbage is not random. Which characters of *which* line are you
looking at, and how many of them? Then stop guessing and look at memory: in gdb,
`break hubconf::Config::assign`, `run data/sensorhub.conf`, and at the third stop go `up` one
frame and print `section`, `line`, `(void*)section.data()` and `(void*)line.data()`.

## Hint 2

`section.data()` is `line.data() + 1`. The section name is not stored anywhere of its own: it
is a window onto the buffer of `line`, at the place where the header text once was. To see
the moment it goes wrong, break right after a header has been accepted
(`break src/config.cpp:116`), set `watch -l *(char*)section.data()` and `continue`. Read the
backtrace gdb shows when the watchpoint fires: which statement of `Config::parse` is at the
bottom of it? And think about why AddressSanitizer does not object to anything it sees there.

## Hint 3

A `std::string_view` is a pointer and a length; it owns nothing. `std::getline(in, line)`
replaces the contents of `line` on every iteration, and — as long as the new line fits the
capacity — it does so *in the same buffer*, which stays allocated and perfectly legal to read.
Every view created from `line` in one iteration is dead in the next. In `Config::parse`, find
the one variable of type `std::string_view` that is declared outside the loop and assigned
inside it. That name must outlive its line, so it needs storage of its own; everything else in
the function can stay a view.
