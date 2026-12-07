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
- `cfm_upp.c`: chapter 2, "Transition Vectors" (the `{code, TOC}` pair the thunk loads) and the Mac OS X ABI Function Call
  Guide, 32-bit PowerPC (r0, r2 and r12 are volatile, so the thunk may use them and need not save r2). The six words are
  our own encodings from the D, XL and XFX instruction formats of "PowerPC Microprocessor Family: The Programming
  Environments"; `tests/ppc-cfm/check_upp.c` compares them with the output of the toolchain's assembler. No binary was
  read or disassembled.
