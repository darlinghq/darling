# Provenance

The core of LaunchCFMApp is clean-room: written only from "Mac OS Runtime Architectures" (Apple, 1997)
and the other public documents named in `GUESS.tsv`, with the PEF container handled by `src/libpef`.
No PEF binary and no Apple binary was read or disassembled. Choices the text leaves open are in
`GUESS.tsv`, one row per choice, added with the code it pins and cited by the host test that pins it.

- `cfm_layout.c`: chapter 8, Table 8-1 (section kinds and protection) and "Section Alignment".
- `cfm_resolve.c`: chapter 8, Listing 8-4 (imported libraries), Table 8-3 (import symbol classes) and
  chapter 1, Listing 1-1 (library versions); chapter 2, "Transition Vectors"; the register notes cite the
  Mac OS X ABI Function Call Guide, 32-bit PowerPC.
- `cfm_launch.c`: chapter 1, "Preparing a Closure" and "Main Symbol" (an application must define a main
  symbol); the 68K refusal follows from "no 68K emulator", not from a document.
- `cfm_run.c`: chapter 1, "Preparing a Closure" (steps 5 and 6), "Initialization and Termination Functions"
  and "Main Symbol"; chapter 4, the return value in GPR3 (p.4-17).
- `cfm_stdclib.c` and `cfm_setjmp.s` (`__setjmp`, `longjmp`, `__C_phase`, `__target_for_exit`): I found no
  public document that describes these names, so beyond ISO C 7.13 (setjmp.h) and the register conventions of the Mac OS X
  ABI Function Call Guide they are rung 6 (GUESS S1 to S5). Their existence and import class come from the
  container data of the QueryCSV PowerPC build (`pefimports`, #3204): `__setjmp` and `longjmp` are class 2,
  `__C_phase` and `__target_for_exit` class 1. No binary's code was read, StdCLib's included. Apple's open
  Libc (rung 1) has a PowerPC `setjmp` of its own, for Darwin's jmp_buf; it was not used here.
