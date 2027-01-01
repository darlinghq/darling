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
| 5 is the parent, 15 the process group; 21 virtual, 22 real memory and 66 "Memory", in bytes; 72 and 73 bytes read and written | Activity Monitor on the same library, where attribute N was N MiB and grew by N KiB a second |
| 51 is the CPU usage in percent, a floating-point number | Activity Monitor: with 12.5 it shows 12.5, with a number of another type nothing |
| Type 2: 24 is the number of threads; 29 to 32 are packets and bytes received, packets and bytes sent | Activity Monitor, in the same way |
| Type 2, in pages: 36 physical memory, 4 wired, 20 compressed; app memory is 34 - 14, cached files 33 + 14, memory used 38 - 33 | Activity Monitor with powers of 3 as values, so that each sum has one meaning |

Guesses, marked `GUESS:` in the source: which of 23 and 24 is the user time, that an interval is in milliseconds, and
that a request with an interval repeats its answer (a hosted Mac answers once, but it has no rows to report either),
that 38 is all memory that is not free, that the loopback interface does not count, and the names of 14, 33 and 34.
Milliseconds fit Activity Monitor: with the interval 5000 it shows a fifth of the increase of attribute 46.

Not known, so there is no value for them: 2, 13, 44, 55 (Activity Monitor asks for them, and shows no difference with a
number, a string or a boolean) and 31, 32, 52, 56, 59, 62, 74 of a process (it reads them), and 1 of the system. Known, but not in Darling: 46,
the number of idle wake-ups; 50, the number of ports; 53 and 54, private and shared memory; and for the system 25 to 28, the
reads, writes and bytes of the disks. The same holds for 72 and 73, whose bytes the kernel library does not count.
Its server counts Linux's buffers as wired and all other pages in use as active, so files are part of the app memory, and
purgeable, compressed and external pages are always 0. Activity Monitor was seen on a host with pages of 16 KB; whether it
takes the size from the system or always uses 16 KB is not known. Requests of type 3 are answered with an empty table and a message in
the log. The functions in `sysmon.c` are stubs.

The names of the constants in `sysmon.h` are ours. The numbers come from `proc_listallpids`,
`proc_pidinfo`, `proc_pid_rusage`, `host_statistics64` and `sysctl`.
