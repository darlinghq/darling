# Environment variables of the classic (68K) launcher

These are read by `LaunchCFMApp` when it runs a 68K program. None of them is needed for a normal run.

| Variable | Values | Effect |
|---|---|---|
| `DARLING_M68K_MODEL` | `68000` to `68040` | the CPU model the program runs on (default 68030) |
| `DARLING_M68K_ADDRESSING` | `24`, `32` | the addressing mode, over the rule of `classic_addressing.h` |
| `DARLING_M68K_JIT` | `0`, `1`, `eager` | the engine's JIT for 68K code. Unset, empty or `1`: on, a block is compiled once it has run often enough; `eager`: at its first run; `0`: off. Any other value is reported and `1` is used. Where the system refuses executable memory, that is reported and the program is interpreted. The 68000 and 68010 models and traced programs are always interpreted |
| `DARLING_M68K_TRACE` | `traps` | the engine names each trap and says how it is served: a cumulative summary every few seconds while the program runs, and at its end, to standard error or to the file `DARLING_M68K_TRACE_OUT` names (appended) |
| `DARLING_M68K_UNSERVED` | `report` | the untranslated-trap report, below |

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
