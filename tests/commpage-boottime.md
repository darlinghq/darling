# Commpage boot time

`commpage-boottime.c` checks that the boot time in the commpage
(`mach_boottime_usec()`, which reads `_COMM_PAGE_BOOTTIME_USEC`) is the value
`kern.boottime` reports, that Libc's `CLOCK_MONOTONIC` is the wall-clock time
minus that boot time, and that it does not go back over a little more than two
seconds. Build it for x86_64, i386 and arm64 and run each in Darling:

```sh
darling shell /Volumes/SystemRoot$PWD/commpage-boottime
```

Every line reads PASS and the exit status is 0. With an argument N, the test
also prints the average cost of N `clock_gettime(CLOCK_MONOTONIC)` calls.
Before the commpage had a boot time, every call asked `kern.boottime` twice.

The same checks pass natively on macOS, where `kern.boottime` has microseconds.
