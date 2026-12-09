# Choosing the half of a universal binary: observations

Black-box observations (AGENTS.md section 3, tier 2) of a universal file of i386 and x86_64 made from `fatprobe.c`,
and the documents (tier 1) the behaviour follows. No PowerPC code can run on the Macs used, so the PowerPC half is
from the documents only.

## Mac OS X 10.14.4 (x86_64 and i386) and macOS 26.7.3 (x86_64)

`fatprobe spawn <file> <list>` calls `posix_spawn` with `posix_spawnattr_setbinpref_np(list)`. The program that is
started prints its architecture. "any" is `CPU_TYPE_ANY`, "-" sets no list.

| Case | 10.14.4 | 26.7.3 |
|---|---|---|
| universal file, no list, from an x86_64 or i386 parent | x86_64 | x86_64 |
| `execv` of the universal file from an i386 parent | x86_64 | not run (no i386) |
| list `i386` | i386 | `spawn=86` (EBADARCH): no i386 on this system |
| list `x86_64`, `i386,x86_64`, `x86_64,i386` | the first entry | x86_64 |
| list `ppc` (not in the file) | `spawn=86` | `spawn=86` |
| list `ppc,i386` | i386 | not run |
| list `ppc,any`, `any`, `i386,any` | x86_64, x86_64, i386 | x86_64 |
| thin x86_64 file, list `i386` | `spawn=86` | starts, x86_64 |
| thin i386 file, list `ppc` | `spawn=86` | not run |
| thin i386 file, no list | i386 | `spawn=86` (no i386 on this system) |
| thin i386 file, list `ppc,any` | i386 | not run |
| `sysctlbyname("sysctl.proc_exec_affinity")` | ENOENT | not run |
| `arch -i386`, `-x86_64`, `-arch i386`, `-32`, `-64` | the named one | `-i386`: "Unknown architecture" |
| `arch -i386 -x86_64`, `-x86_64 -i386` | the first | not run |
| `arch -ppc` | "Unknown architecture: ppc" | same |
| `arch -i386` of a thin x86_64 file | "Bad CPU type in executable" | not run (posix_spawn of a thin file ignores the list) |
| `ARCHPREFERENCE=i386 arch <file>` | i386 | not run |

Launch Services (10.14.4, `open -n App.app --args log <file>`; an application of the universal file; ad-hoc signed
after the Info.plist is in place, and built for 10.13 or later, because AMFI refuses the launch of an application
built for 10.9):

| Info.plist | architecture launched |
|---|---|
| none | x86_64 |
| `LSArchitecturePriority` [i386, x86_64] / [x86_64, i386] / [i386] | i386 / x86_64 / i386 |
| `LSArchitecturePriority` [ppc] | x86_64 (an unusable list is the regular choice, not a failure) |
| `LSArchitecturePriority` [ppc, i386] / [ppc, x86_64, i386] | i386 / x86_64 |
| `LSArchitecturePriority` [bogus, i386] | i386 |
| `LSRequiresNativeExecution` | x86_64 |
| `LSRequiresNativeExecution` and [i386, x86_64] / [ppc, i386] / [ppc] | i386 / i386 / x86_64 |
| `LSPrefersPPC` | x86_64 (no Rosetta) |
| thin i386 application, with `LSArchitecturePriority` [x86_64] | i386 (launched, not refused) |
| thin x86_64 application, with `LSArchitecturePriority` [i386] | x86_64 |
| `LSExecutableArchitectures` [i386] | x86_64 (not the key that orders) |

## Documents (the archived Leopard reference library)

- posix_spawnattr_setbinpref_np(3) (2007-08-22): the first listed architecture the universal binary has is used; no
  match fails the spawn with EBADARCH; `CPU_TYPE_ANY` last falls back to the standard order.
- arch(1) (2006-11-12): `ppc`, `ppc64`, `i386`, `x86_64`; `-arch name` or `-name`; several names are tried in order;
  `ARCHPREFERENCE` and `archSettings` plists; "the operating system on an intel processor will try running a 32-bit
  powerpc architecture" when no Intel architecture is in the file.
- Universal Binary Programming Guidelines, Second Edition, appendix "Rosetta": the kernel starts the PowerPC binary
  with Rosetta when the file has no native one; the Info window option "Open using Rosetta" and the Info.plist key
  `LSPrefersPPC` (its default); `sysctlbyname("sysctl.proc_exec_affinity")`, with `CPU_TYPE_POWERPC`, "controls the
  preferred CPU type for sublaunched processes"; `LSRequiresNativeExecution` prevents the Rosetta launch;
  `sysctl.proc_native` tells whether a process is translated (ENOENT means native).
- Information Property List Key Reference: `LSArchitecturePriority` (array of i386, ppc, x86_64, ppc64, in the order
  of priority; a PowerPC name before the Intel ones means Rosetta), `LSRequiresNativeExecution` ("always runs the
  application using the binary compiled for the current architecture").

## What the documents leave open (decided in this change, marked in the code)

- Where the per-application "Open using Rosetta" setting is stored (the dictionary `LSOpenUsingRosetta` of the
  preferences domain `com.apple.LaunchServices`, keyed by bundle identifier or path).
- The error of a launch refused by `LSRequiresNativeExecution` (`kLSNoExecutableErr`).
- That the programs started by a PowerPC process keep the PowerPC half (the maintainer's description of Rosetta).
- A thin file is not checked against a binary-preference list: macOS 26 starts it, 10.14 refuses a mismatch; the
  more permissive behaviour is followed.
