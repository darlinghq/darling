# CFM-68K runtime: a condensed specification

Source: "Mac OS Runtime Architectures" (Apple, 31 January 1997), cited as **RT** with the book's own page
numbers ("RT 9-6" is page 9-6). Chapters 3, 5, 6, 8 and 9 are covered as asked, plus the parts of
chapters 1, 2, 7 and Appendix B that the CFM-68K loader and calling path cannot be understood without.
Structure layouts are given as offset/size tables, which are facts about a format; the prose is
ours. Every statement carries a page reference. Where RT is silent the point is a row in the GUESS
table at the end (ids `CG1` and up, kept apart from the `G` ids of `GUESS.tsv`). Figures 9-1 to 9-7
were also checked against pages rendered with `pdftoppm`, because the text extraction loses the offset
labels; so were Figures 6-5 and 6-6. Page numbers were checked per PDF page (book page 9-1 is PDF page 207).

**Scope.** Chapter 9 describes MPW implementations and says others are possible (RT 9-3 note). `CODE` 6,
`%_segLoader`, the segment header use and MakeFlat output may therefore differ for another toolchain, for
example CodeWarrior (CG23). Nothing here is a general rule beyond what RT states.

## Clean-room note

- This note is written from RT only. No Apple header (Universal Interfaces), ROM, System file,
  leaked source or disassembly was consulted. Constants RT does not give (selectors, flag bits) are
  listed as GUESS rows and come from Multiversal or Inside Macintosh when a task needs them, never from
  Apple's headers.
- **`%_segLoader` and any toolchain vendor's runtime linked into a third-party app are Apple (or vendor)
  code inside that app.** The `rseg` 1 code section holds `%_segLoader` (RT 9-10). MPW's runtime
  libraries are one example (RT B-13 links `NuRTLib.o` and `NuMacRuntime.o`; `NuRTLib.o` is needed only to
  patch the segment manager through `Runtime`, RT B-1); other vendors' runtimes are covered the same way.
  None of it may be read statically (disassembled, decompiled or inspected as machine code), including to
  diagnose a crash. Demand analysis is dynamic only: run the app, log the traps and the transition vectors
  it executes, print segment:offset and registers at a fault, never a disassembly (plan top section;
  AGENTS.md clean-room rule).
- Permitted reading is limited to fixed-format words RT documents: `cfrg`, `rseg` 0 fields, segment headers,
  jump-table and transition-vector counts and words, PEF headers and relocations. Never follow a jump-table
  entry or a vector to its target and decode what is there.
- Fixtures are built byte by byte from this note. A fixture's `%_segLoader` is our own model of that
  routine, labelled as a model in every proof (CG1, CG2).

## 1. Requirements and launch (ch. 3, ch. 1, ch. 7)

| Fact | Ref |
|---|---|
| Target needs System 7.1 or later, a 68020 or later CPU, and the CFM-68K runtime library (part of the system or the "CFM-68K Runtime Enabler" extension) | RT 3-10 |
| Without the Code Fragment Manager, launching a CFM-68K app shows a message saying the Enabler is needed | RT 3-10 |
| Classic code tests for CFM with Gestalt selector `gestaltCFMAttr`, bit `gestaltCFMPresent` of the response (RT gives neither value) | RT 3-10, CG12 |
| The Process Manager reads the app's `'cfrg'` 0: present and naming CFM-68K code, it launches that code; absent, the app is classic and runs its `'CODE'` resources | RT 3-10 |
| A fat app with PowerPC code in the data fork and `CODE` in the resource fork: a 68k Process Manager ignores `cfrg` 0 and runs `CODE` | RT 7-3 |
| A fat app with PowerPC and CFM-68K code has one `cfrg` 0 array pointing at both containers; the 68k Process Manager launches the CFM-68K one | RT 7-4 |
| A fat shared library keeps both fragments in the data fork, `cfrg` 0 pointing at each | RT 7-4 |
| Without file mapping, RAM must hold every library the program needs (8 MB suggested) | RT 3-11 |
| CFM-68K programs run side by side with classic 68k applications | RT 3-10 |
| The `cfrg` 0 entry of a CFM-68K application differs from a PowerPC one in: architecture `kMotorola68KCFragArch`, locator kind `kResourceCFragLocator` (segmented app stored in resources), resource type `kRSEG` and ID `kSegIDZero` (so the first container is resource `'rseg'` 0). Fragment type is `kApplicationCFrag` | RT 1-32 (Listing 1-8), RT 1-33 |
| A shared library's `cfrg` entry is the same for both architectures except the architecture field | RT 1-33 |
| PEF container architecture field is `m68k` for CFM-68K (`pwpc` for PowerPC) | RT 8-5 |

Launch by `CODE` 6 (System 7.1 only) is in section 5. Since 7.5 the Process Manager launches directly (RT 9-8).

## 2. Data types (ch. 5)

| Type | Size | Align | Notes | Ref |
|---|---|---|---|---|
| UInt8, SInt8, Boolean | 1 | 1 | Boolean: 0 false, nonzero true | RT 5-3 |
| UInt16, SInt16 | 2 | 2 | | RT 5-3 |
| UInt32, SInt32, pointer | 4 | 4 | big-endian, two's complement | RT 5-3, 5-4 |
| float | 4 | 4 | IEEE 754 | RT 5-3 |
| double | 8 | 8 | IEEE 754 | RT 5-3 |
| extended | 10 or 12 | 4 | SANE 80-bit or MC68881 96-bit, depending on the build tool; not to be used in imported or exported interfaces | RT 5-3, 5-4 |

Aggregates: the size of a struct or union is a multiple of 2 (a trailing pad byte if needed); members other than 1-byte types sit on a 2-byte boundary with a pad byte if needed; 1-byte members, scalar or array, are packed into the next byte (RT 5-4). Bit-field layout is undefined and not to be used across a library interface (RT 5-6).

## 3. Calling convention (ch. 5)

Stack grows down. Arguments are pushed right to left, the return address last (RT 5-5); this is the classic 68k C order (RT 5-5 note).

| Rule | Detail | Ref |
|---|---|---|
| Fixed-argument routine | callee pops the return address and all arguments (the `RTD #n` of Listings 2-3 and 2-4 does it) | RT 5-5, 2-14 |
| Variadic routine | callee pops only the return address; the caller removes the arguments | RT 5-5 |
| Minimum argument alignment | 4 bytes, for pushed arguments and for prolog and `alloca` space | RT 5-5 |
| 1- and 2-byte integers | the value travels in the least significant byte(s) of a 4-byte slot, the remaining 3 or 2 bytes are undefined padding (CG15) | RT 5-5, 5-6 |
| struct, union, extended | image sits in the most significant bytes of the slot, pad after it | RT 5-6 |
| 4-byte scalars, pointers, float | pushed as they are | RT 5-6 |
| double | 8-byte memory image | RT 5-6 |
| 10-byte extended | 2 pad bytes pushed first, then the 10 bytes | RT 5-6 |
| 12-byte extended | pushed as is | RT 5-6 |
| struct or union not a multiple of 4 | 2 pad bytes pushed first, then the image | RT 5-6 |
| Variadic part, 1- and 2-byte integers and Boolean | converted to SInt32, pushed as 4 bytes | RT 5-7 |
| Variadic part, float and double | both pushed as an 8-byte double (float converted first) | RT 5-7 |
| Variadic part, anything else | as fixed | RT 5-7 |
| Return, 1-byte | least significant byte of D0, upper 3 bytes undefined | RT 5-7 |
| Return, 2-byte | low 2 bytes of D0, upper 2 undefined | RT 5-7 |
| Return, pointer, 4-byte integer, float | D0 | RT 5-7 |
| Return, small struct or union | low bytes of D0 (4 bytes fill D0; 2 bytes take the low word) | RT 5-7 |
| Return larger than 4 bytes (double, extended, large struct or union) | a result pointer is pushed after every visible argument, at call time; it must address space large enough; the callee returns that address in D0 | RT 5-7 |
| Frame | two long words at -4(A6) and -8(A6) are reserved; routines that call through procedure pointers or across fragments must have an A6 frame and reserve them; leaf and in-fragment-only routines need neither; A6 is used only as the frame pointer | RT 5-8 |

Registers (Table 5-2, RT 5-8 for D0 to A4, RT 5-9 for the rest):

| Register | Preserved by a call | Note |
|---|---|---|
| D0 to D2, A0 | no | |
| D3 to D7 | yes | |
| A1 | no | carries the transition-vector address plus 4 on indirect and cross-fragment calls |
| A2 to A4 | yes | |
| A5 | direct (in-fragment) calls: yes; indirect and cross-fragment calls: no | base of the direct data area (A5 world) and of the jump table |
| A6 | yes | back link and frame pointer on cross-fragment calls |
| A7 | | stack pointer |
| F0 to F3 | no | when present |
| F4 to F7 | yes | when present |
| CR (condition codes) | no | the table's last row, "bits set by compare instructions"; the 68k condition-code register (RT 5-9) |

## 4. Indirect addressing and A5 switching (ch. 2, supporting)

| Fact | Ref |
|---|---|
| A5 is the base register. Global, static and imported data are reached as A5 plus a build-time offset, which gives the address of a pointer to the item; an imported routine is reached the same way and the pointer addresses a transition vector | RT 2-11 |
| A procedure pointer in CFM-68K points to a transition vector | RT 2-12 |
| Library transition vectors hold two 4-byte items: code address and the callee's direct-data (A5 world) address; application vectors add a third segment field | RT 2-12 |
| Transition vectors live above the jump table in the callee's direct data area, as segmentation requires | RT 2-12 |
| A direct call is `BSR.L` to the internal entry and keeps the caller's A5 | RT 2-12 |
| An indirect call: load the vector address into A1, `MOVE.L (A1)+,A0`, `JSR (A0)`, then reload A5 from the caller's saved copy | RT 2-13 |
| The switch is done by glue in the callee: at the external entry A1 points at the vector's second word, `MOVE.L (A1),A5` runs, then control falls into the internal entry (`LINK A6`, save A5 with the other registers). The caller's code only loads A1, calls and restores A5 | RT 2-13, 2-14 (Listings 2-3, 2-4) |
| Saved A5 lives at -12(A6) in the listing, or in a register, at the routine's choice | RT 2-14, 2-15 |
| Allowed omissions: skip saving A5 in the prolog when the routine makes no indirect or cross-fragment calls (direct calls are fine, it may still use A5); drop the external entry and the vector for routines never called indirectly; keep a vector but drop the `MOVE.L (A1),A5` for a routine that never touches A5. Direct calls between code segments of a segmented library use the jump table, so they use A5 | RT 2-15 |

## 5. Mixed Mode for CFM-68K (ch. 6, ch. 7)

| Fact | Ref |
|---|---|
| Classic 68k code never knows about Mixed Mode; CFM-based code must invoke it when a mode switch is possible | RT 6-4 |
| Mixed Mode knows argument sizes, not types, so it cannot pass floating-point values; pass pointers | RT 6-5 |
| A universal procedure pointer is either a classic 68k code pointer or a pointer to a routine descriptor (code address, parameter signature, calling convention) | RT 6-5 |
| CFM code calling a pointer that may be classic 68k uses `CallUniversalProc(ptr, procInfo, args...)`; if the pointer is a routine descriptor, the mode switch happens, otherwise the call proceeds and returns directly to the caller | RT 6-6, 6-7 |
| Classic 68k code calls CFM code by always passing a universal procedure pointer; for CFM code the supplier provides a routine descriptor, a wrapper that is not part of the routine | RT 6-7 |
| The first instruction of a routine descriptor is an A-line instruction invoking Mixed Mode; Mixed Mode does the switch from the descriptor's data, then calls the CFM code's **transition vector** | RT 6-7, 6-8 (Figure 6-1) |
| Constructing descriptors in classic code for CFM code you cannot change is allowed | RT 6-9 |
| The routine record fields `procDescriptor` (offset from the start of the resource when `kProcDescriptorIsRelative` is set) and the flag `kFragmentNeedsPreparing` (set for CFM code that Mixed Mode must have prepared) are the only descriptor fields RT names; a fat resource holds one routine record per architecture; a CFM-68K plus classic 68k fat resource is allowed | RT 7-5, 7-6 |
| The routine flags word (RoutineFlagsType): `kProcDescriptorIsAbsolute` = 0x00; `kProcDescriptorIsRelative` = 0x01 (the entry point address is relative to the beginning of the routine descriptor); `kFragmentNeedsPreparing` = 0x02; `kUseNativeISA` = 0x04; `kDontPassSelector` = 0x08 (not for 680x0 routines); `kRoutineIsDispatchedDefaultRoutine` = 0x10; only 5 of the 16 bits are defined | Inside Macintosh: PowerPC System Software, Mixed Mode Manager Reference, "Routine Flags" (https://developer.apple.com/library/archive/documentation/mac/PPCSoftware/PPCSoftware-24.html; public documentation, rung 3) |

Switch frames (RT 6-15 to 6-17). Both are shown top (high address) to bottom.

**Classic 68k to CFM-68K** (Figure 6-5, RT 6-16; mode switch needs no virtual machine, so the frame is small, RT 6-15). Entered through the descriptor's trap.

| From the caller's frame | Meaning |
|---|---|
| local variables, result space, classic parameters, return address | the classic caller's frame, outside the switch frame |
| saved A6, **low bit set** | first word of the switch frame; the bit marks a switch frame (RT 6-15 note) |
| CFM-68K parameters (from offset 8) | translated from the descriptor |
| return address (offset 4) | into Mixed Mode's epilogue |
| A6 back chain (offset 0) | the lowest word; the figure's arrow runs from the offsets 0, 4, 8 up to the saved-A6 word, i.e. the back chain points at the saved A6 |

On return Mixed Mode copies the result to its proper place (register or stack), pops the frame and the return address, and pops the caller's parameters too if the caller used Pascal convention (RT 6-16).

**CFM-68K to classic 68k** (Figure 6-6, RT 6-17). Entered through `CallUniversalProc`.

| From the CFM caller's frame | Meaning |
|---|---|
| CFM-68K parameters, return address, saved A6 | the CFM caller's frame |
| `0xFFFFFFFF` (offset 0) | first word of the switch frame, the indicator |
| reserved (shaded; the figure draws it taller than a word and gives no size, CG24) | switch frame |
| result space, classic parameters, return address | switch frame: the classic call's frame as pushed |
| A6 back chain | starts the classic callee frame; the figure's arrow points it at the `0xFFFFFFFF` word |
| local variables | classic callee |

On return the result goes to D0 and the switch frame is popped (RT 6-17).

## 6. PEF container items as they apply to m68k (ch. 8)

RT states one container format for both architectures, "virtually identical" for libraries (RT 9-3). It gives no
m68k-specific relocation opcodes. The items below are the ones whose reading is architecture-specific.

| Item | m68k reading | Ref |
|---|---|---|
| Container architecture field | `m68k`; version stays 1 | RT 8-5 |
| Init, term and main entries | the loader header gives section and offset of the **transition vector** of the init and term routines and of the `main` symbol (-1 section when absent). Application vectors are 12 bytes (RT 9-6, 9-7), library vectors 8 bytes (code, A5; RT 9-7). What `main` points at in an m68k container is not stated (CG20) | RT 8-17, 9-6, 9-7 |
| Symbol class "direct data area (TOC) symbol" | the A5 world | RT 8-21 |
| Import binding | a pointer in the caller's data starts as 0 and a relocation adds the address of the imported vector to it | RT 8-21, 8-26 |
| Vector fix-up in the exporter | the vector holds two offsets (of the code in its code section, of the base register in the data section); one relocation adds the code section address to the first word, steps 4 bytes, adds the data section address to the second | RT 8-24 to 8-27 (Figures 8-9 to 8-11); the 12-byte application vector is CG22 |
| A5 value | Figure 8-9 shows the vector holding an offset of the base-register address in the data section, which one relocation turns into an address; so A5 need not equal the data section start (our reading, CG9) | RT 8-25, 8-27 (Figure 8-11), 9-12 |
| Data section compression | the data section of an app's `rseg` 1 and of a flattened library is stored compressed, which we read, as an inference, as the PEF pattern-initialized data section (CG19) | RT 9-10, 9-11 |
| Flattened shared library | MakeFlat turns `CODE` resources (except `CODE` 0 and 6) into code sections, adds relocations, flattens jump table and vectors (section 9), makes a new `cfrg` 0 and adds a debug section | RT 9-11 |

## 7. Application structure (ch. 9)

A CFM-68K application is a hybrid: segmented like a classic app, but with new segment headers, a new jump table form and a transition-vector table. There is no `%A5Init` segment, and `CODE` 0 does not hold the jump table (RT 9-3). Libraries are plain PEF (RT 9-3).

### 7.1 Segment header (Figure 9-1, RT 9-4)

The header is the same size as the classic far-model header (RT 9-4 note), 0x28 bytes, followed by code.

| Offset | Size | Meaning |
|---|---|---|
| $00 | 2 | version `$FFFD`; must equal the jump-table flag entry's version |
| $02 | 2 | reserved, 0 |
| $04 | 4 | A5 offset of the first jump-table entry |
| $08 | 4 | number of jump-table entries |
| $0C | 4 | A5 offset of the first transition vector |
| $10 | 4 | number of transition vectors |
| $14 to $27 | 5 x 4 | reserved, 0 |
| $28 | | code |

### 7.2 Jump table (Figure 9-2, RT 9-5)

The figure shows 32 bytes of zero above A5, then the entries; `CurJTOffset` is a label with an arrow at the first entry (A5 + 32), not a stored field. Layout in order (entry sizes inferred, CG5; loaded form CG21):

| Entry | Content |
|---|---|
| classic-format entry | `$0004`, `MOVE.W #6,-(SP)`, `_LoadSeg`: loads segment 6 (CFM launch, section 7.5) |
| flag entry | `$0000`, `$FFFD` (version), `$0000` |
| reserved entry | zero |
| first regular entry, then more | segment number (word), `_LoadSeg` (`$A9F0`, RT 9-12), segment offset (**byte** offset) |

MPW builds with near-model size limits unless `-bigseg` is given (RT 9-5 note). The segment offset in a jump-table entry is in bytes, in a transition vector in words (RT 9-7).

### 7.3 Application transition vector (Figure 9-3, RT 9-6)

12 bytes, in the transition-vector table, in the A5 world above the jump table. There is one for every exported routine and every routine whose address is taken in any way (RT 9-6).

| Offset | Size | Unprepared | Prepared, before load | Prepared, after load |
|---|---|---|---|---|
| $0 | 4 | `%_segLoader` offset | `%_segLoader` address | function address |
| $4 | 4 | A5 offset | A5 address | A5 address |
| $8 | 4 | segment number and segment **word** offset (bit boundaries: CG6) | same | same |

The Code Fragment Manager fills in the `%_segLoader` address and the A5 address at preparation time (RT 9-7). A library vector is 8 bytes (code, A5) because it needs no segment word (RT 9-7). The prepared vector's first word is what `JSR (A0)` reaches, so a not-yet-loaded routine would run `%_segLoader` first (inference from the figure and RT 2-13, CG1).

### 7.4 `CODE` 0 (Figure 9-4, RT 9-7)

Only a start-up jump table, not the app's.

| Offset | Size | Meaning |
|---|---|---|
| $00 | 4 | above-A5 size |
| $04 | 4 | below-A5 size |
| $08 | 4 | jump-table size |
| $0C | 4 | jump-table offset |
| $10 | 8 | one entry: `$0004`, `MOVE.W #6,-(SP)`, `_LoadSeg` |

### 7.5 `CODE` 6 (RT 9-8), never run by us

Under MPW it carries the System 7.1 launch code. Its six steps: refuse on PowerPC with a message (replaceable by `'STR '` -20227); require the Runtime Enabler (message replaceable by `'STR '` -20029); read `cfrg` 0 and let CFM pick the fragment; have CFM prepare the app and its import libraries; add CFM clean-up to `ExitToShell`; call the app's main. The System 7.5 and later Process Manager launches directly without it (RT 9-8). We do the same (clean-room and plan C3): we read `cfrg` 0, prepare, call main, and install our own `ExitToShell` clean-up.

### 7.6 `rseg` 0 (Figure 9-5, RT 9-8, 9-9)

Loaded and retained by CFM as the resource `cfrg` 0 names. It holds no code, only a copy of the `rseg` 1 container header plus extras (RT 9-8, 9-9). Its container-ID field is `'rseg'`, not `'peff'`. We treat it as not a PEF container (inference, CG7, CG8): RT does not say so, but a reader checking the PEF tag cannot accept it.

| Offset | Size | Field |
|---|---|---|
| $00 | 4 | format identifier |
| $04 | 4 | container ID = `'rseg'` |
| $08 | 4 | architecture ID = `'m68k'` |
| $0C | 4 | version = 1 |
| $10 | 4 | date/time stamp |
| $14 | 4 | old definition version number |
| $18 | 4 | old implementation version number |
| $1C | 4 | current version number |
| $20 | 2 | number of sections |
| $22 | 2 | number of loadable sections |
| $24 | 4 | memory address |
| $28 | 4 | number of exported symbols |
| $2C | 4 | reserved |
| $30 | 2 | secondary resource ID |
| $32 | 2 | last valid `'CODE'` resource |
| $34 | 4 | below-A5 size |
| $38 | | end (0x38 bytes) |

All ten fields $00 to $23 match the PEF container header's field order and sizes (RT 8-5). $24 sits in the slot PEF calls `reservedA` ("must be set to 0", RT 8-5) but `rseg` 0 uses it as "memory address". The meaning of $24 and of the last fields is a GUESS (CG7).

### 7.7 `rseg` 1 (RT 9-10)

The executable fragment, a PEF container released after launch. Sections: (1) a data section holding the app's jump table, transition-vector table and globals, compressed, replacing `%A5Init`; (2) a loader section with the import libraries, imported symbols and any exports; (3) a code section holding **`%_segLoader`**, which "patches the `_LoadSeg` and `_UnloadSeg` A-line instructions" so they work in the CFM-68K environment. CFM uses the `rseg` resources to build the direct data area, do the A5 relocations and bind libraries, keeps `rseg` 1 in the application heap while preparing (as `%A5Init` is for classic apps), and releases it afterwards (RT 9-10).

### 7.8 The `RTLib` view of the segment loader (Appendix B, supporting)

The only description RT gives of what the patched segment manager exposes. It is written for `NuRTLib.o` (CFM-68K) and `RTLib.o` (far model); the interface is identical (RT B-1).

| Fact | Ref |
|---|---|
| An app that patches `_LoadSeg` or `_UnloadSeg` under far model or CFM-68K must go through `Runtime(RTPB*)`; near-model apps patch normally | RT B-1 |
| `NuRTLib.o` serves segmented apps only; a nonsegmented A5 world (a shared library) gives `eRT_not_segmented` | RT B-1, B-4 |
| The patched segment manager owns four user vectors, null by default: pre-load, post-load, pre-unload, load-error; installing a handler replaces the null vector | RT B-3, B-4, B-5 |
| Version of an A5 world: `$0000` near model, `$FFFD` CFM-68K, `$FFFF` far model | RT B-10 (Table B-4) |
| In CFM-68K `fJTAddr` is always a transition vector address, never a jump-table entry; for `_UnloadSeg` it is the address passed in (B-6). Do not assume a jump-table entry layout: it varies between far model and CFM-68K (B-6). `kRTGetJTAddress` also takes a vector in CFM-68K (B-11) | RT B-6, B-11 |
| A handler sees a state record: version, SP at the trap, vector address, D0-D7 and A0-A6, segment number, resource type (normally `'CODE'`), size, in-core flag, call type (0 `_LoadSeg`, 1 through a pointer or virtual call) and an error code | RT B-5, B-6 |
| `kRTLoadSegbyNum` (CFM-68K only) loads a segment by number with `GetResource` and calls no user vectors | RT B-12 |
| `kRTPreLaunch` and `kRTPostLaunch` do nothing in CFM-68K, which cannot call `_Launch` or `_Chain` | RT B-12 |

## 8. Shared library conversion (ch. 9)

An unflattened (segmented) library differs from an app in three ways: 8-byte vectors, an uncompressed data section, and a `cfrg` 0 that marks a library (RT 9-11). Flattening (MakeFlat, RT 9-10 to 9-13):

| Conversion | Detail | Ref |
|---|---|---|
| Jump-table entry | segment number dropped; `_LoadSeg` (`$A9F0`) replaced by `JMP Abs.L` (`$4EF9`); the function's offset in the section copied into the long; one relocation per entry adds the code section address | RT 9-11, 9-12 (Figure 9-6) |
| Flattened entry layout | unused word, `$4EF9`, offset long: 8 bytes | RT 9-12 (Figure 9-6) |
| Transition vector | one relocation per vector adds the section address and the A5 address to the offsets; before: one long with segment number and function offset (boundaries CG6), then A5 offset; after: function offset in section, A5 offset | RT 9-12 (Figure 9-7) |
| Offset units | the unflattened vector's function offset is in words and its A5 offset in bytes; flattening converts the function offset to bytes | RT 9-13 |
| Runtime vector | function address, A5 address | RT 9-13 (Figure 9-8) |
| Static constructors and destructors | MakeFlat adds a data block at the top of the A5 world (two new transition vectors, offsets of the library's own init and term routines, and the contents of the code segment `%_Static_Constructor_Destructor_Pointers`) and a code section `%_CPlus_Static_Init_Term` with the two routines, then marks those as the library's init and term | RT 9-13 |
| `__init_lib`, `__term_lib` | a library's own init and term routines do not need to call them (MakeFlat handles construction); an app's own routines must call `__init_app` and `__term_app` | RT 9-13 |

## GUESS

What RT leaves open, with the working assumption the C-tasks will use. Status: `open` means a task must either avoid depending on it or label it; `inference` means the text strongly suggests it; `policy` is our choice.

| id | area | what RT leaves open | working assumption | basis | status |
|---|---|---|---|---|---|
| CG1 | `%_segLoader` contract | its register and stack contract at entry, how it finds the segment and offset, how it loads (`GetResource` of `'CODE'`, locking, relocation of the segment's A5 and segment-relative words), what it writes back, and how it reaches the function | entered by `JSR (A0)` from the call sequence with A1 = vector + 4, so the third long is at 4(A1); loads segment, rewrites the vector's first long with the function address (Figure 9-3, third state), jumps to it with the caller's stack and registers intact; the segment header's counts and offsets drive any fix-ups | RT 2-13, 5-8 (A1 holds the vector plus 4), 9-6, B-5, B-6, B-12 | open: only a labelled model in fixtures; the real routine is never read (clean-room note) |
| CG2 | `%_segLoader` patch timing | when the `_LoadSeg` and `_UnloadSeg` patches are installed (at CFM preparation, in a fragment init routine, on the first call into it, at first load of a second segment) and whether they chain to the original traps | not assumed; our loader never installs them. C3 tests a model that patches through `SetTrapAddress`; our own `_LoadSeg` exits loudly on a `$FFFD` segment when no patch is present | RT 9-10 says only that the code patches | open |
| CG3 | `_LoadSeg` on `$FFFD` | whether the unpatched classic `_LoadSeg` handles a CFM-68K segment | it does not; refuse with a message that names the segment | RT 9-4 (version must match), 9-10 | policy; implemented in `classic_segload.c`, proven through a prepared CFM-68K image in `check_cfm68k_run.c` (an unpatched `_LoadSeg` refuses CODE 2 by name) |
| CG4 | `_UnloadSeg` | what unloading does to the vector (does the first long return to the `%_segLoader` address) and what `UnloadSeg` takes in CFM-68K (a vector address, RT B-6) | the vector returns to its "before loading" state; unloading is allowed to be a no-op for us, as segments are never purged | Figure 9-3 shows three states, no transition is stated | open |
| CG5 | jump-table entry sizes | exact widths of the flag and reserved entries in Figure 9-2 | 8 bytes each, like the classic-format entry and a regular entry: flag = word 0, word `$FFFD`, long 0; reserved = 8 zero bytes | Figure 9-2 and the far-model Figure 10-10 (RT 10-23) | inference |
| CG6 | vector word bit boundaries | the app vector's third long (Figure 9-3, 12-byte application vector, RT 9-6) and the unflattened library vector's first long (Figure 9-7, 8-byte library vector, RT 9-11 first bullet, 9-12) are drawn with tick labels `31 30 / 20 / 0` and `31 / 24 / 0`. Read as boundaries, 30-20 and 19-0 or 30-21 and 20-0 (9-3); 31-24 and 23-0 or 31-25 and 24-0 (9-7). The figures describe different vector kinds, so they do not contradict each other | preferred reading (one rule for both figures: each tick label is the top bit of its field, as the lone bit 31 is): app, bit 31 zero, segment number bits 30 to 21 (10 bits), word offset bits 20 to 0 (21 bits); unflattened library, segment number bits 31 to 25, offset bits 24 to 0. The tests/m68k-classic/cfm68k fixture uses the app reading (its README, CF4). The earlier reading (app: 30 to 20 and 19 to 0; library: 31 to 24 and 23 to 0) takes the tick as the bottom bit of the upper field and is kept as the alternative; a loader on real data checks the segment number against the segment count | RT 9-6, 9-12 | open |
| CG7 | `rseg` 0 fields | $24 is `reservedA` in the PEF header ("must be 0", RT 8-5) yet `rseg` 0 calls it "memory address", so `rseg` 0 is not a valid PEF header by libpef's own rule. Meaning of "memory address" ($24), "number of exported symbols" ($28), "secondary resource ID" ($30), "last valid `'CODE'` resource" ($32) and "below-A5 size" ($34); only names are given | $30 is the ID of the `rseg` 1 resource (RT 9-8, 9-9 "location of the executable fragment"); $32 is the highest `CODE` ID; $34 matches `CODE` 0's below-A5 size; $24 is filled by CFM at preparation; $28 copies the container's export count | RT 9-8, 9-9 | inference |
| CG8 | `rseg` 0 header words | the format identifier value (named but not given) and whether the container ID `'rseg'` is also what stops a PEF parser | `'Joy!'` as in PEF (RT 8-5); `pef_open` already refuses it as a bad tag2 (`pef.c:98-99`); C1 adds a test | RT 8-5, 9-9 | inference |
| CG9 | A5 value | what "A5 address" is relative to (data section start plus the below-A5 size, so A5 points into the middle of the world) and how the loader sizes the A5 world | A5 = base of the instantiated data section plus its build-time A5 offset (RT 9-12 says the offset is added); size from `CODE` 0 and `rseg` 0 | RT 8-25, 9-12 | inference |
| CG10 | A5 and entry | (assumes `main` is a vector, CG20) A5 for the first call into the app's main, for init and term routines CFM calls, and for the fragment's `__init_app`; whether A1 is set for them | the loader sets A1 to the vector's second word and A5 to the vector's A5 word before the first instruction, as an indirect call would | RT 2-13 (the callee glue loads A5 from A1) | inference [C5 (classic_cfm68k_start): init, main and term are entered through their vectors with A1 and A5 set from them, and the fixture's nine checks pass in the engine; the fixture is ours, so this shows consistency, not that Apple's loader does the same] |
| CG11 | A5 across Mixed Mode | RT does not state that Mixed Mode loads A1 or A5 when it calls a CFM-68K vector from a descriptor, nor whether it restores A5 on return; `CurrentA5` (low memory) versus the register is not mentioned for CFM-68K; A5 at interrupt time or in a callback from the Toolbox is not mentioned | C6 loads A1 = vector + 4 and lets the callee glue set A5; the caller's A5 is restored after return (Mixed Mode) | RT 6-7 ("calls the transition vector"), 2-13 | open |
| CG12 | Gestalt | the `gestaltCFMAttr` four-character code and the value of bit `gestaltCFMPresent` | take them from Multiversal or Inside Macintosh when C7 lands; not from Apple headers | RT 3-10 gives names only | open [C5 does not answer gestaltCFMAttr; it is left to C7, which reports it once the CFM API lands] |
| CG13 | routine descriptor | layout of the descriptor and routine record, and how a record says "CFM-68K" (instruction-set field, flag values); how the transition vector address is stored (relative or absolute) | taken from Inside Macintosh: PowerPC System Software (IM-MX, plan citation) by C6; RT names only the A-line first instruction and two flags. The fixture (CF9) writes ISA kM68kISA, routineFlags 0x04 (Listing 2-5's absolute, prepared, kUseNativeISA) and a transition vector address: the Mixed Mode doc makes procDescriptor a vector only for prepared PowerPC code, and kFragmentIsPrepared is 0x00, so nothing public marks a CFM-68K routine; C6 must decide | RT 6-7, 7-5, 7-6 | open |
| CG14 | fixed-argument hidden pointer | whether, in a fixed-argument routine, the callee pops the hidden result pointer too | yes: it is one of the parameters pushed at call time, so the callee's pop count includes it | RT 5-5, 5-7 | inference |
| CG15 | pad bytes | the byte position of the undefined pad in a 1- or 2-byte slot, and the value of the pad | small integers: value in the last (low-order, high-address) byte(s) of the slot, pad before them; aggregates: image first, pad after; we write zero | RT 5-5, 5-6 ("least significant", "most significant bytes", padding pushed before) | inference |
| CG16 | `cfrg` choice | a `cfrg` 0 with no `m68k` entry and no `CODE` resources; a `m68k` entry of kind other than `kRSEG` or `kSegIDZero` | refuse with a message naming what was found | RT 3-10, 7-3 cover only present-or-absent and the PowerPC-plus-classic fat case | policy |
| CG17 | 68000 | what the real system says on a 68000; whether a 68020 requirement also implies an FPU | `DARLING_M68K_MODEL=68000` refuses with a message; no FPU is assumed | RT 3-10 | policy |
| CG18 | application constructors | who calls an application's static constructors and destructors; RT only says apps must call `__init_app` and `__term_app` | run by the app's own startup code; we add nothing | RT 9-13 | open |
| CG19 | jump table in the data section | where inside the compressed data section the jump table, vector table and globals sit | follow the segment headers' A5 offsets and the container's relocations; the data section is the A5 world image | RT 9-4, 9-10 | inference |
| CG20 | `main` target | what `mainSection` and `mainOffset` designate in an m68k container: a transition vector (as init and term, RT 8-17) or a code address; for an application, a 12-byte vector or a segment-relative word | a vector (12 bytes in an application, 8 in a library), like init and term; if a fixture or app shows otherwise, the loader reports it by name | RT 8-17 says "main symbol", RT 9-6 says a vector exists for every exported or address-taken routine | open [C5 (classic_cfm68k_start): the fixture's main is entered as a 12-byte application vector; no real application has been run] |
| CG21 | jump-table entry, loaded form | what a regular entry looks like after its segment loads, and how the patched `_LoadSeg` gets from an entry reached by `JSR` to the segment and routine (the entry's words, or the stack and registers) | no assumption: RT B-6 says not to assume the entry layout and that `fJTAddr` is always a vector in CFM-68K. We build entries in the unloaded form of Figure 9-2 only. A loader resolves calls through vectors where it can; the fixture's model also reads the entry (CF5): its patched _LoadSeg is entered by a trap that carries only the return address, so it must; RT B-6's caution is for code that has to survive other layouts | RT 9-5, B-6 | open |
| CG22 | vector relocation | how the 12-byte application vectors are relocated: what the `%_segLoader` offset is relative to (the `rseg` 1 code section is the obvious base), whether the container's PEF relocations do it (RT 9-7 says CFM sets the addresses at preparation time), and how a 12-byte stride fits Figure 8-11, whose instruction adds to two consecutive words and moves 4 bytes at a time | the loader applies the container's relocations as written; if they do not reach the first two longs of each vector, C3 adds the `%_segLoader` section base and the A5 base itself, using the segment header's vector count and offset (7.1); the third long is never relocated | RT 8-27, 9-6, 9-7 | open |
| CG23 | toolchain scope | RT 9-3 notes that chapter 9 describes MPW implementations and others are possible; `CODE` 6, `%_segLoader`, the segment-header use and MakeFlat output may differ for another toolchain (for example CodeWarrior) | accept only what RT states; anything else is reported by name | RT 9-3 | open |
| CG24 | Figure 6-6 reserved area | the size of the shaded "Reserved" area in the CFM-68K to classic switch frame; the figure draws it taller than a word and gives no size | a model of Mixed Mode may choose any size; nothing reads it | RT 6-17 | open |
