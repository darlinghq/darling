# libsysmon: where the facts come from

Clean-room: no Apple code, header or disassembly was read. The facts come from programs of our own on macOS 26
(hosted runners of GitHub Actions in `cristim/darling`) and from Activity Monitor of macOS 26 in Darling, which was
given a libsysmon of our own that writes down its calls and answers with made-up numbers.

| Fact | Source |
|---|---|
| Names of the functions and classes | Already in Darling |
| `sysmon_request_create(type, handler)`; types 1 to 3 work, a request of type 0 or 4 aborts at the latest when an attribute is added; classes of a request and a table | Runs 52103801727, 52104094541 |
| The handler gets a table, on a queue that is not the main queue. A second argument was not an object, so it is taken for a leftover | Runs 52104094541, 52107677993 |
| One answer for a request, also if it is executed twice or was cancelled before; any number is accepted as an attribute | Run 52107677993 |
| A request that is executed without attributes aborts | Run 52104094541 |
| A program without Apple's entitlement gets a table without rows | Run 52104094541 |
| The list of `sysmon_request_add_attributes` ends with 0 | Calls of Activity Monitor |
| Type 1 has a row for each process, type 2 is about the system | Activity Monitor: attributes it asks for, and its number of processes is the number of rows of type 1 |
| Values are XPC objects; 4 is the process ID, 6 the user ID, 12 the name, 36 the number of threads | Activity Monitor: columns in which the made-up values appear, and the rows that it lists |
| 23 and 24 are CPU times in nanoseconds | Activity Monitor: CPU Time shows their sum |

Guesses, marked `GUESS:` in the source: which of 23 and 24 is the user time, that an interval is in milliseconds, and
that a request with an interval repeats its answer (a hosted Mac answers once, but it has no rows to report either).
Milliseconds fit Activity Monitor: with the interval 5000 it shows a fifth of the increase of attribute 46.

Not known, so there is no value for them: 2, 5, 13, 15, 44, 51, 55 (Activity Monitor asks for them) and 21, 22, 31, 32,
50, 52, 53, 54, 56, 59, 62, 66, 72, 73, 74 (it reads them). 46 is the number of idle wake-ups, which Darling does not
count. Requests of types 2 and 3 are answered with an empty table and a message in the log. The functions in
`sysmon.c` are stubs.

The names of the constants in `sysmon.h` are ours. The rows come from `proc_listallpids` and `proc_pidinfo`.
