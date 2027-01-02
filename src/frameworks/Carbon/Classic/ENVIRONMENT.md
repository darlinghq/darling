# Environment variables of the classic (68K) launcher

These are read by `LaunchCFMApp` when it runs a 68K program. None of them is needed for a normal run.

| Variable | Values | Effect |
|---|---|---|
| `DARLING_M68K_MODEL` | `68000` to `68040` | the CPU model the program runs on (default 68030) |
| `DARLING_M68K_ADDRESSING` | `24`, `32` | the addressing mode, over the rule of `classic_addressing.h` |
| `DARLING_M68K_JIT` | `0`, `1`, `eager` | the engine's JIT for 68K code. Unset, empty or `1`: on, a block is compiled once it has run often enough; `eager`: at its first run; `0`: off. Any other value is reported and `1` is used. Where the system refuses executable memory, that is reported and the program is interpreted. The 68000 and 68010 models, traced programs and contexts with a guest window (`m68k_create_window` with a base other than 0, as on macOS arm64) are always interpreted: for a window every value other than `0` is ignored (one line on stderr if it was set by hand) |
| `DARLING_M68K_TRACE` | `traps` | the engine names each trap and says how it is served: a cumulative summary every few seconds while the program runs, and at its end, to standard error or to the file `DARLING_M68K_TRACE_OUT` names (appended) |
| `DARLING_M68K_UNSERVED` | `report` | the untranslated-trap report, below |
| `DARLING_CLASSIC_IDLE_TRACE` | any | how the program polls, below |

## The polling trace

With `DARLING_CLASSIC_IDLE_TRACE` set, every 5 s (and for the rest when the run returns or the program quits, not after a failed callback) lines that start with `classic-idle:` go to standard
error: the time they cover, the calls of each polling trap, how often `GetNextEvent` waited (`waited`), was not yet the 8th poll in a row
(`streak`) or had a reason not to wait, and the program's own time between two traps (`gap-us`). For the count of every trap, set
`DARLING_M68K_TRACE=traps` as well.

- Reasons overlap: one poll can count under several.
- With windows of the window system `streak` says that the last activity was under 100 ms ago, and `direct-write` that the screen's memory was not known to be unchanged when the poll would have waited.
- A poll that would have waited does not when the program worked since the last poll returned (`own-work`): it ran 50,000 or more 68k instructions, or it used 1 ms of CPU time or more and also ran a trap other than those that only ask or convert (`idle=neutral` in `trap-status.tsv`) or switched to PowerPC code. With an engine that does not count instructions, the 1 ms of CPU time alone counts. A poll in a callback, or on another thread, never waits and leaves what the waits go by alone. Nor does it wait when its thread, the polls themselves included, has not yet used a quarter as much CPU time since the last wait as that wait lasted (`after-wait`). `own-us` counts the polls by the CPU time the program used since the last poll returned.
- With a HIToolbox that lacks `_HIWaitNextEventFor`, no `GetNextEvent` waits.
- `Button`, `StillDown`, `WaitMouseUp`, `GetMouse` and `GetKeys` wait too, after 100 ms without drawing, an event or a trap that does more than ask, on either screen, and only for an unchanged answer; `EventAvail`, `GetOSEvent`, `OSEventAvail` and `WaitNextEvent` with no sleep do the same when they find no event, and then look again. A loop with several polling calls waits once a round, and `TickCount` never waits. `waited` counts these waits as well; the other reasons are `GetNextEvent`'s, apart from `own-work`, `after-wait` and `direct-write`. They need `_HIWaitForNewEvent`.
- `event` says that a poll returned an event and reset the streak; it does not explain that poll.
- Only the main thread is counted, its callbacks included.
- `gap-us` includes Darling's own work at the engine's event-poll slices and the SANE packs that the engine serves.

## The untranslated-trap report

Darling does not serve every trap of the classic Toolbox and Operating System. By default a program that calls a trap
nothing serves stops at the first one, and the launcher says which:

    LaunchCFMApp: <path>: the trap Foo is not served yet (pc 0x... (CODE 1:0x0004))

To find out everything a program needs in one run, set `DARLING_M68K_UNSERVED=report`. The launcher then does not stop:
every call of a trap without a routine returns the Operating System error `unimpErr` (-4) in D0, with no argument removed
from the stack (which arguments such a trap takes is not known), and is counted. When the run ends, by a return from the
program, `ExitToShell`, or a failure, the launcher prints one line per trap in the order they were first met, to stderr:

    LaunchCFMApp: <path>: 2 traps had no routine in this run (trap word, name, calls, first call):
    LaunchCFMApp: <path>:   0xA9C0 Foo 12 0x00829004 (CODE 1:0x0004)
    LaunchCFMApp: <path>:   0xA03F Bar 1 stub pc 0x00f00010

The first call is the address of the trap instruction (with the CODE resource and offset when it is in a loaded segment),
or the stub's own pc when the program entered the stub by a jump. A program may misbehave after the first unserved
Toolbox trap, since its arguments stay on the stack, so the list is complete only as far as the program gets. Any other
value of the variable is ignored.
