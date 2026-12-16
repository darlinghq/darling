# CFM-68K application fixture (plan rows C3 and C5)

A CFM-68K application built byte by byte from "Mac OS Runtime Architectures" (RT, Apple 1997) and our own 68k source.
No toolchain builds CFM-68K, and no real application, `%_segLoader` or MPW runtime was read. Provenance is in each file's
header; the clean-room rule is in AGENTS.md.

```
flock -w 900 /tmp/agent-locks/darling-build.lock bash -c 'ulimit -v 4000000; tests/m68k-classic/cfm68k/build.sh'
```

It prints `PASS` after assembling the 68k sources (`tools/m68k-toolchain`), writing the resources (`gen_container.py`),
building the resource fork with Darling's Rez (`common/rez.sh`), and running `check_structure.py`, the libpef round trip
`roundtrip.c` and `test_mutations.py`. Running the application needs the engine and an installed Darling; `run.sh` does it by hand (plan task C5-6), and the engine tests `classic_cfm68k_start` and `classic_cfm68k_run` run it in CI without Darling.

`prebuilt/` holds the four assembled 68k blobs (`segloader.bin code0.bin seg1.bin seg2.bin`) because CI has no m68k-elf
binutils or Rez; the engine tests of C3 load them and run `gen_container.py` over `segloader.bin`. They are built from the
sources here and nothing else. `prebuilt/SOURCES.sha256` records the sha256 of those sources and of the blobs, and
`prebuilt/TOOLCHAIN` the binutils that assembled them; ctest `classic_cfm68k_prebuilt` fails when either side changes
alone. After editing `segloader.s`, `code0.s`, `seg1.s`, `seg2.s` or `cfm68k.inc`, run `build.sh --update-prebuilt` and
commit `prebuilt/`; `build.sh --check-prebuilt` recompiles and `cmp`s them (needs the binutils only).

`gen_container.py` also writes `rseg1_noimports.bin`: the container without its ten imports (the loader section has no
library or symbol, the first two `RelocSmByImport` blocks become one `RelocIncrPosition` over the same eight bytes and the last eight are left out). The
production resolver refuses the first import, `CallUniversalProc`, until Mixed Mode is wired, so the loader tests of C3 prepare
the variant; `main`, which uses the imports, never runs there. ctest `classic_cfm68k_noimports` (`check_noimports.py`) fails if the
variant differs from the original in anything but those imports. Nothing else reads the variant; `build.sh`, `check_structure.py`,
`roundtrip.c` and `test_mutations.py` see the original.

## What the fixture is

| Resource | Content | RT |
|---|---|---|
| `cfrg` 0 | one `m68k` application member, resource locator, `'rseg'` ID 0 | Listing 1-2, 1-3, 1-8 |
| `rseg` 0 | the 0x38-byte descriptor; its secondary resource ID (1) names the container | Figure 9-5 |
| `rseg` 1 | a PEF container: section 0 code (the model `%_segLoader`), section 1 pattern data (the A5 world), section 2 loader | ch. 8, 9-10 |
| `CODE` 0 | the start-up entry only | Figure 9-4 |
| `CODE` 1, 2 | `$FFFD` segment headers, then our own code | Figure 9-1 |
| `SIZE` -1 | 32-bit compatible, 128 KB | Process Manager |

The A5 world holds the jump table with its `$FFFD` flag entry (Figure 9-2), five 12-byte application transition vectors
(Figure 9-3), ten imported pointers, two static routine descriptors (Mixed Mode Manager, Listing 2-5) and a block for the QuickDraw globals. `main` returns
`PASS_ALL` (0x7FFFF) in D0, one bit per check, after it:
- calls the A-line trap `_BitXor`;
- calls segment 2 through the jump table, which calls segment 1 back;
- calls a segment 2 routine twice through its transition vector (the first call goes through the model `%_segLoader`,
  the second finds the function address in the vector);
- passes a routine descriptor for its callback to the import `CallUniversalProc` (variadic, the caller pops), with A5
  cleared across the call so the callback must set its own from the vector;
- calls the second import, `NewGestalt` (fixed arguments, the callee pops), with a descriptor for a selector function,
  then the `_Gestalt` trap, so the Gestalt Manager calls that function through its descriptor with a Pascal frame;
- calls `_InitGraf`, `_InitWindows` and `_NewWindow` (an invisible window, NIL storage), then the imports `RegisterAppearanceClient`
  and `SetThemeWindowBackground(window, 1, true)` with the Pascal frame, and checks that the window is not NIL and that both give noErr;
- calls `GetThemeMenuBarHeight(&height)`, `IsThemeInColor(8, true)` and `DrawThemeFocusRect(&rect, true)` (an out pointer, a Boolean result, a rectangle and a Boolean), and checks noErr and a height written, a true result, and noErr.
- calls `NavLibraryVersion()`, `NavGetDefaultDialogOptions(&options)` and `NavDisposeReply(&reply)` on a reply of zeros through the three `NavigationLib` vectors with the C frame, and checks 0x00000100, noErr with the default flags 0xE4, and noErr, and that the stack pointer is the same after each of the three (the callee popped its own arguments).

The first two imports are from `InterfaceLib`; `RegisterAppearanceClient`, `SetThemeWindowBackground`, `GetThemeMenuBarHeight`, `IsThemeInColor` and `DrawThemeFocusRect` (one routine of each frame shape of Appearance 1.0.1) are imported from `AppearanceLib`
(GUESS C109 of the classic layer); `NavLibraryVersion`, `NavGetDefaultDialogOptions` and `NavDisposeReply` (C frames: no argument, one pointer, one pointer) from `NavigationLib` (GUESS C143). The fragment's init function takes a pointer to the initialization block and
returns noErr, as RT 1-35 requires.

**The model.** `segloader.s` is OUR MODEL of the app's own `%_segLoader`, not Apple's routine (RT says only that it
"patches the `_LoadSeg` and `_UnloadSeg` A-line instructions"). Its fragment init function patches both traps through
`_SetToolTrapAddress`; with the patch a jump table call reaches segment 2, and `_LoadSeg` on a `$FFFD` segment with no patch
is refused by name (check_cfm68k_run.c). Every test that runs it must say it is a model (CG1, CG2).

## What is proven here, and what is not

Checked on the host, against RT where RT is explicit and else against the GUESS rows CFn below (and CGn of
`src/libpef/CFM68K.md`): the byte layout (`check_structure.py`, from RT alone, no libpef), libpef preparing the container
and the relocated vector words (`roundtrip.c`), and that each check can fail (`test_mutations.py`: 61 structure and 10
round trip mutants).

An out-of-tree run exists: a scratch harness (not committed, it needs the unmerged engine's Moira) ran `main` on a 68020
with poisoned memory and registers, called init with an init-block pointer and checked its result and the stack
balance, and got `PASS_ALL`. It emulated the traps, the two import stubs and the Gestalt Manager's descriptor call
natively, so it did not model real Mixed Mode, `GetResource`, the `_LoadSeg` dispatch or a real `%_segLoader`. Those need
the engine, which C5 (`classic_cfm68k_start`, `run.sh`) now covers. The fat 68k+PPC `cfrg` of C5 is not built.

## GUESS rows

RT is silent on these. Each is a fixture choice, not a fact. Rows CG1 to CG24 of `src/libpef/CFM68K.md` apply too.

| id | what RT leaves open | choice here | related |
|---|---|---|---|
| CF1 | what `%_segLoader` is entered with and what it does | entered as an indirect call is (`MOVE.L (A1)+,A0`, `JSR (A0)`), so A1 is the vector + 4 and the vector's third long is at 4(A1); loads the segment, writes the function address into the vector's first long, jumps with the caller's stack, A1 and A5 unchanged (the callee's glue sets A5) | CG1 |
| CF2 | when the patches are installed; the init function's contract | in the fragment's init function, a vector in the code section. RT 1-35: it gets a pointer to the fragment initialization block and must return 0 or preparation fails; as a fixed-argument C routine it pops that argument (RT 5-5): `moveq #0,d0`, `rtd #4`. How the loader passes the block, and in which register the result is read, are not stated (D0, as every C result) | CG2, CG10 |
| CF3 | what a segment offset counts from | the start of the segment resource, header included (jump table: bytes; vector: words). RT 9-4 and 9-5 show the CFM-68K header and entries without a rule; the far model it is modelled on says "the byte offset from the beginning of the segment" (RT 10-20, header Figure 10-11 on 10-24), and its unloaded entry holds the 4-byte offset and gets the segment number from the entry itself (10-20, Figure 10-8). M1's near model does not: its offsets count after the 4-byte header (`m1.inc`; `check_structure.py` takes the target as HEADER + offset), with 2-byte offsets and the segment number in an instruction. Header-included is the far-model rule, assumed here by analogy. Open | RT 9-4, 9-5, 9-7, 10-20, 10-24 |
| CF4 | the third long of a vector | bit 31 clear, segment number in bits 30 to 21, word offset in bits 20 to 0. Figure 9-3's tick labels are 31, 30, 20, 0; read as the top bit of each field (as for the single bit 31), that gives 30-21 and 20-0, and Figure 9-7's 31, 24, 0 gives 31-25 and 24-0 by the same rule. The other readings (30-20, 19-0) are in CG6. Open | CG6 |
| CF5 | how a jump table entry is entered | the caller does `JSR entry+2` (the trap word); the trap's return address is then entry + 4, so the patch finds the segment number at -4 and the byte offset at 0; the table keeps its unloaded form. RT B-6 says not to assume the entry layout: the model must, because a patched `_LoadSeg` is entered by a trap with only that return address; a model that resolved through a vector would not be reached from `JSR entry`. Open | CG21 |
| CF6 | CODE 0's sizes | above-A5 = everything above A5 in the A5 world (jump table, vectors, imported pointers, descriptors), below-A5 = rseg 0's field at $34 = the lowest global's offset rounded up to 8, jump table size 8 (the start-up entry) | CG7 |
| CF7 | what a vector's A5 word is | the data section start + the below-A5 size (A5 points into the middle of the world) | CG9 |
| CF8 | what `main` and init name | each a 12-byte vector in the data section; main's goes through `%_segLoader`, init's names a code section routine and has no segment | CG20 |
| CF9 | how a routine descriptor marks a CFM-68K routine | ISA `kM68kISA` (0), `routineFlags` 0x04, `procDescriptor` the address of the routine's transition vector. The Mixed Mode doc (RoutineRecord, p. 2-36/2-37) makes `procDescriptor` an entry point for 680x0 code with `kProcDescriptorIsAbsolute`, and a transition vector only for PowerPC code that is prepared; `kFragmentIsPrepared` is 0x00, so it cannot mark anything. The fixture extends Listing 2-5's flags (absolute, prepared, `kUseNativeISA` 0x04) to ISA m68k and reads that combination, with a vector, as CFM-68K; a classic descriptor with flags 0 stays distinguishable, but a classic 68k descriptor built with Listing 2-5's flags would also be 0x04 (`kUseNativeISA`), so the marker is not guaranteed distinct; C6 must decide. Nothing public defines it. Open | CG13, CG11 |
| CF10 | the `cfrg` constants RT names but does not give | `kDefaultStackSize` 0, `kNoAppSubFolder` -1, `kIsCompleteCFrag` 0, `kNoVersionNum` 0 (RT says 0), `kApplicationCFrag` 1 and `kResourceCFragLocator` 2 (Multiversal's enum order; RT A-2 renames `kOnDiskSegmented`), `kRSEG` `'rseg'`, `kSegIDZero` 0 | RT 1-28 |
| CF11 | the `cfrg` member layout | RT Listing 1-3 (extension count at 40, member size at 42, the name at 44); Multiversal's `cfir_t` has one 16-bit length at 40 and the name at 42 and differs | |
| CF12 | the rseg 0 fields | $20 and $22 copy the container's counts, $24 and $2C zero, $28 the export count (0), $30 = 1, $32 the highest CODE ID, $34 the below-A5 size | CG7 |
| CF13 | which relocations fix the vectors | `RelocTVector12` over the five vectors (first word + code base, second + data base, third untouched), `RelocSmByImport` for each imported pointer, `RelocBySectD` for each descriptor; the code section is position independent and has none | CG22 |
| CF14 | the data section's storage | pattern data: one zero run, one block copy | CG19 |
| CF15 | the imports | three libraries (`InterfaceLib`: `CallUniversalProc`, `NewGestalt`; `AppearanceLib`: `RegisterAppearanceClient`, `SetThemeWindowBackground`, `GetThemeMenuBarHeight`, `IsThemeInColor`, `DrawThemeFocusRect`; `NavigationLib`: `NavLibraryVersion`, `NavGetDefaultDialogOptions`, `NavDisposeReply`), class transition vector; the pointers live in the A5 world, start 0 and are filled with the vectors' addresses (RT 2-11, 8-21). `CallUniversalProc` is the variadic import a callback needs (RT 6-6); `NewGestalt` is a fixed-argument one that takes a descriptor the Toolbox then calls synchronously (`_Gestalt`) | |
| CF16 | section share kinds, names | code global (4), data process (1), loader global (4), no names | RT 8-8 |
| CF17 | the convention of a Toolbox-called CFM-68K routine | the selector function is a plain C routine (`rtd #8`) and its descriptor's procInfo is the Pascal one the Gestalt Manager uses (0x3E0); Mixed Mode converts the Pascal frame to the C frame (selector at 4(sp), response pointer at 8(sp), result in D0.W). The Mixed Mode doc does not say which convention a descriptor's procInfo names for CFM-68K code. Open | CG13 |
