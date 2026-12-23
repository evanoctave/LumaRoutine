# Solution — dbg-018 The daemon that ignores every section of its configuration

Everything below was run on Linux x86-64 with g++ 13.3 (libstdc++), clang++ 18.1 and gdb 15.1.

## 1. Read the pattern

```text
  line  8  [ost ] host = broker.example.com
  line  9  [ort ] port = 8883
  line 10  [lien] client_id = hub-rack3
  line 11  [eepa] keepalive = 30
```

The header that should apply is `[mqtt]`: the name is 4 characters long and starts at column 1
of its line. The stored "section" of every key is 4 characters long and equals columns 1–4 of
**the key's own line** (`h|ost |`, `p|ort |`, `c|lien|t_id`, `k|eepa|live`). After
`[sensors.bme280]` (14 characters) the fragment is 14 characters long. So the parser remembers
*where* the section name was and *how long* it was, but not *what* it was. That is exactly what
a `std::string_view` is: a position and a length.

The two keys before the first header are right because the initial value is the constant
`Config::kGlobalSection`, a string literal with static storage duration that nobody overwrites.

## 2. Look at the memory

```console
$ gdb -q build/hubconf-check
(gdb) break hubconf::Config::assign
(gdb) run data/sensorhub.conf
Breakpoint 1, hubconf::Config::assign (this=0x7fffffffb2a0, section="global", key="log_level", value="info", line=4) at src/config.cpp:146
(gdb) continue 2
Breakpoint 1, hubconf::Config::assign (this=0x7fffffffb2a0, section="ost ", key="host", value="broker.example.com", line=8) at src/config.cpp:146
(gdb) up
#1  0x000055555555906c in hubconf::Config::parse (in=...) at src/config.cpp:134
134	        cfg.assign(section, key, std::move(*value), lineno);
(gdb) print line
$2 = "host      = broker.example.com"
(gdb) print (void*)line.data()
$3 = (void *) 0x55555557e4a0
(gdb) print (void*)section.data()
$4 = (void *) 0x55555557e4a1
(gdb) print section.data() - line.data()
$5 = 1
(gdb) print section.size()
$6 = 4
(gdb) print line.capacity()
$7 = 80
```

`section` points one byte into the buffer that belongs to `line`. Now catch the write. Line
116 is the `continue;` right after `section = name;`:

```console
(gdb) break src/config.cpp:116
(gdb) run data/sensorhub.conf
Breakpoint 1, hubconf::Config::parse (in=...) at src/config.cpp:116
(gdb) print section
$1 = "mqtt"
(gdb) print line
$2 = "[mqtt]"
(gdb) watch -l *(char*)section.data()
Hardware watchpoint 2: -location *(char*)section.data()
(gdb) continue
Hardware watchpoint 2: -location *(char*)section.data()

Old value = 109 'm'
New value = 111 'o'
__memcpy_avx512_unaligned_erms () at ../sysdeps/x86_64/multiarch/memmove-vec-unaligned-erms.S:345
(gdb) bt 6
#1  ... std::char_traits<char>::copy (__s1=0x55555557e4a0 "host      = brok/sensorhubd.pid", __s2=0x55555557c5a9 "host      = broker.example.com\nport      = ...
#2  ... std::__cxx11::basic_string<...>::_S_copy (...)
#3  ... std::__cxx11::basic_string<...>::_M_append (this=0x7fffffffb170, ...)
#4  ... std::getline<char, ...>(std::basic_istream<...>&, std::__cxx11::basic_string<...>&, char)
#5  0x00005555555590ac in hubconf::Config::parse (in=...) at src/config.cpp:101
(gdb) frame 5
101	    while (std::getline(in, line)) {
(gdb) print section
$1 = "ost "
```

At the breakpoint the view is correct (`"mqtt"`). The very next `std::getline` copies the next
line into the same buffer (destination `0x55555557e4a0`, the address from above), and the
`'m'` under the view becomes the `'o'` of `host`. Nobody wrote to `section`; the bytes it looks
at were replaced.

The `\x0076` on line 16 is the same thing seen at the end of a short line: the buffer first
held `address  = 0x76` (15 characters), then `interval = 5` (12 characters and a terminator)
was copied over its beginning. A 14-character window starting at offset 1 therefore sees
`nterval = 5`, the new terminator `\0`, and the last two characters of the *previous* line,
`76`, which were never overwritten.

## 3. Why the sanitizers are silent

AddressSanitizer checks every access against the *allocation state* of the address: is this
byte inside a live heap block / stack object / global? The buffer of `line` is allocated once
(here with capacity 80 because the banner comment is long), stays allocated for the whole loop
and is read strictly inside its bounds. All accesses are to valid memory; only the *meaning*
of the bytes changed. UBSan checks operations (shifts, overflows, misaligned or null
dereferences); none occur. A view of valid-but-rewritten storage is invisible to both.

ASan does speak up when the buffer has to grow between a header and its key, because growing
frees the old block. Input (two lines, no banner, so the capacity is still small):

```text
[a-section-with-a-long-name]
this_key_is_on_a_line_that_is_much_longer_than_the_header_above_it = 1
```

```console
$ make clean && make SAN=1 && build/hubconf-check grow.conf
==765==ERROR: AddressSanitizer: heap-use-after-free on address 0x503000000041 ...
READ of size 26 at 0x503000000041 thread T0
    ...
    #8 0x55c62c20de34 in hubconf::Config::assign(std::basic_string_view<...>, std::basic_string_view<...>, std::__cxx11::basic_string<...>, int)
    #9 0x55c62c20c751 in hubconf::Config::parse(std::istream&) src/config.cpp:134
0x503000000041 is located 1 bytes inside of 31-byte region [0x503000000040,0x50300000005f)
freed by thread T0 here:
    ...
    #6 ... std::__cxx11::basic_string<...>::_M_mutate(...)
    #7 ... std::__cxx11::basic_string<...>::_M_append(char const*, unsigned long)
    #8 ... std::getline<...>(...)
    #9 0x55c62c20c825 in hubconf::Config::parse(std::istream&) src/config.cpp:101
```

"1 bytes inside of 31-byte region … freed by … getline" is the same defect in its other
costume. The 3.1 unit tests and the CI inputs never had a long line after a short header.
Small inputs can even pass by accident: if the lines that follow are too short to reach the
header's columns, the old bytes are still there.

```console
$ printf '      [net]\na=1\nb=2\n' > tiny.conf && build/hubconf-check tiny.conf
stored assignments:
  line  2  [net] a = 1
  line  3  [net] b = 2
```

(The name sits at offset 7; `a=1` and its terminator only overwrite offsets 0–3.) That is how
the change got through review, tests and sanitizers.

## 4. Root cause

In `Config::parse`:

```cpp
std::string line;
std::string_view section = kGlobalSection;     // declared OUTSIDE the loop
while (std::getline(in, line)) {
    const std::string_view text = trim(strip_comment(line));
    ...
        section = name;                        // `name` is a view into `line`
        continue;
    ...
    cfg.assign(section, key, std::move(*value), lineno);   // used in a LATER iteration
}
```

`std::string_view` is a non-owning pair (pointer, length). It is valid only while the
characters it refers to exist *and are unchanged*. The standard's rule for `std::string`
([string.require]): references, pointers and iterators to the elements of a `basic_string` may
be invalidated by any call of a non-const member function (other than a few accessors) and by
passing the string as a non-const reference argument to a library function — `std::getline`
is both. So every view derived from `line` (`text`, `name`, `key`, the value before
`unquote`) dies at the next `getline`. All of them are used within the same iteration and are
fine — except `section`, which by its purpose must survive to later iterations. The 3.0 code
had `std::string section`; the performance change turned every `std::string` in the function
into a `std::string_view`, one too many.

Formally the later read through `section` is undefined behaviour. In practice it reads
whatever the buffer holds now (or freed memory after a reallocation).

## 5. The fix

`solution/src/config.cpp`:

```cpp
std::string section{kGlobalSection};           // owns its characters
...
    section.assign(name);                      // copies them out of `line`
```

`Config::assign` takes a `std::string_view` parameter, to which `std::string` converts
implicitly, so nothing else changes. This is correct because the section name now has storage
that is independent of `line` and lives until `parse` returns. The performance goal is kept:
`section.assign()` reuses the capacity of `section` and allocates only when a header is longer
than any header before it (and never for names of 15 characters or fewer with libstdc++'s
small-string buffer); comment lines, blank lines and rejected lines still allocate nothing.

```console
$ make test
...
ok   generated_fleet_file
86 checks, 0 failed
$ make run
  line  8  [mqtt] host = broker.example.com
  line  9  [mqtt] port = 8883
  line 10  [mqtt] client_id = hub-rack3
```

Also run: `make CXX=clang++ SAN=1 test` → `86 checks, 0 failed`, no report.

## 6. Alternative fixes

| Fix | Verdict |
|---|---|
| Keep section names in a `std::vector<std::string>` (or `std::deque`) owned by the `Config` and let `section` be an index into it | Correct; also removes the duplicated section string per entry. More change than needed here. A `string_view` into a `std::vector<std::string>` element would dangle again for short names when the vector grows (small-string buffers move with the elements) — use an index or a `std::deque`/`std::list`. |
| Read the whole file into one `std::string` first and take all views into that buffer, which is kept alive as a member of `Config` | Correct and the fastest design (zero copies), but `Config` must then never be copied naively and the buffer must never be modified. A real design decision, not a bug fix. |
| Declare `std::string line` inside the loop | Not a fix: the view then refers to a destroyed object, and the next iteration's `line` usually reuses the same storage. Same symptom. |
| Copy `section` into a `std::string` only inside `assign` (already done) | Not a fix: the copy is made too late, after the buffer has been overwritten. |

## Prevention

* **Coding rule:** `std::string_view` (like `std::span`, iterators and references into
  containers) is a *parameter and local-temporary* type. Do not let one outlive the statement
  or loop iteration in which its owner is guaranteed unchanged; never store one in a variable
  with a longer lifetime than — or a different modification schedule from — the owner. If it
  must persist, copy into an owning type.
* **Review question** for every `string_view` variable: "What owns these characters, and what
  is the next thing that modifies or destroys the owner?" A view declared outside a loop and
  assigned inside it should always get this question.
* **Test:** the 3.1 tests checked tokenizing of single lines and single sections. Multi-line
  state (the current section) needs tests where *other* lines follow — `rack_file`,
  `entries_carry_their_section` and `generated_fleet_file` in `tests/test_config.cpp`.
* **Tooling:** no warning of g++ 13 or clang++ 18 fires here (`-Wall -Wextra -Wpedantic`;
  `-Wdangling-gsl` and `-Wdangling-reference` only see temporaries that die at the end of a
  full expression). ASan catches the variant in which the buffer is reallocated, so a fuzzer
  or property test that feeds lines of random length under ASan would have found it quickly;
  ASan cannot see the in-place overwrite. Lifetime-annotation checkers
  (`[[clang::lifetimebound]]`, the Core Guidelines lifetime profile) aim at this class but do
  not model `getline` invalidating `line` (unverified for current releases).
* **Habit:** when corrupted text is *made of pieces of your own input*, suspect a non-owning
  view or pointer into a reused buffer before you suspect the parser logic.
