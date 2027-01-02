# Provenance

The core of LaunchCFMApp is clean-room: written only from "Mac OS Runtime Architectures" (Apple, 1997)
and the other public documents named in `GUESS.tsv`, with the PEF container handled by `src/libpef`.
No PEF binary and no Apple binary was read or disassembled. Choices the text leaves open are in
`GUESS.tsv`, one row per choice, added with the code it pins and cited by the host test that pins it.

- `cfm_layout.c`: chapter 8, Table 8-1 (section kinds and protection) and "Section Alignment".
- `cfm_resolve.c`: chapter 8, Listing 8-4 (imported libraries), Table 8-3 (import symbol classes) and
  chapter 1, Listing 1-1 (library versions); chapter 2, "Transition Vectors"; the register notes cite the
  Mac OS X ABI Function Call Guide, 32-bit PowerPC; CFM-68K import routing via `m68k_stub` follows
  chapter 9 (pp. 9-6 to 9-7, 8-byte `{code, A5}` vectors) and GUESS X8.
- `cfm_libmap.c` (which Darling images back which CFM library name, GUESS L6 and L13): the library names are the
  ones in the container data of the sample files (`pefimports`, #3204) and in public documentation of the
  classic libraries (the Mac OS 9 split of InterfaceLib); the images and their install names are Darling's own
  CMake files (`darling_ppc_library`, `darling_ppc_framework`); the walk follows `dlsym(3)`. The libraries of a single manager
  (`AppleScriptLib` to `SpeechRecognitionLib`, GUESS L15) and their functions are the ones that the availability comments of the public
  10.4 headers name. No binary was read.
- `cfm_launch.c`: chapter 1, "Preparing a Closure" and "Main Symbol" (an application must define a main
  symbol); the 68K refusal follows from "no 68K emulator", not from a document.
- `cfm_m68k.c` and `cfm_m68k_marshal.c` (tasks C2 and C4, calling CFM-68K routines and dispatching imported stubs on the 68k engine):
  chapter 5 "Calling conventions" (pp. 5-4 to 5-7: arguments right to left, the result pointer after the visible arguments,
  the callee pops), Inside Macintosh Pascal calling conventions (I-90 to I-91), chapter 2 (p. 2-13: A1 at the second word of
  the vector, the external entry loads A5), chapter 9 (pp. 9-7, 9-12: the 8-byte vector), chapter 3 (p. 3-10: a 68020 or later),
  and G1b's Multiversal-generated `classic_cfm68k_marshal.h` (supplemented by `Threads.h` and `cfm_bridge.c`
  rung 2, GUESS X6; NavigationLib is refused here, `Navigation.h` rung 2); the engine's interface is `emu_m68k.h`. GUESS X1 to X8. No binary was read.
- `cfm_run.c`: chapter 1, "Preparing a Closure" (steps 5 and 6), "Initialization and Termination Functions"
  and "Main Symbol"; chapter 4, the return value in GPR3 (p.4-17).
- `cfm_stdclib.c` and `cfm_setjmp.s` (`__setjmp`, `longjmp`, `__C_phase`, `__target_for_exit`): I found no
  public document that describes these names, so beyond ISO C 7.13 (setjmp.h) and the register conventions of the Mac OS X
  ABI Function Call Guide they are rung 6 (GUESS S1 to S7). Their existence and import class come from the
  container data of the QueryCSV PowerPC build (`pefimports`, #3204): `__setjmp` and `longjmp` are class 2,
  `__C_phase` and `__target_for_exit` class 1. No binary's code was read, StdCLib's included. Apple's open
  Libc (rung 1) has a PowerPC `setjmp` of its own, for Darwin's jmp_buf; it was not used here.
- `cfm_stdclib.c` (`__p_CType`, GUESS S9): no public document describes it either. An application imports it as data
  (`pefimports`); its own code (a third-party program, inspected for diagnosis only) reads a pointer from it and tests bits
  0x08 and 0x20 of the byte at the character's index. The table's classes are ISO C 7.4; its bit values are the widely published
  System V <ctype.h> layout, which those two tests agree with (inference). StdCLib and Apple's headers for it were not read.
- `cfm_qd.c` (InitGraf's fill of the QuickDraw globals): Inside Macintosh, "Imaging With QuickDraw" chapter 2
  (InitGraf, Table 2-1, Listing 2-1; the BitMap record), chapter 3 (the Pattern record), chapter 8 (the Cursor
  record). Apple's public archive PDF; no binary was read and the values come from Darling's own QuickDraw.
- `cfm_bridge.c` (the other classic initialization calls): Inside Macintosh, "Macintosh Toolbox Essentials"
  chapters 3, 4 and 6 (InitMenus, InitWindows, InitDialogs), "Text" chapter 4 (InitFonts), "Memory" chapter 2
  (MaxApplZone), "Imaging With QuickDraw" chapter 8 (InitCursor). Apple's public archive PDFs; no binary was read.
- `cfm_upp.c`: chapter 2, "Transition Vectors" (the `{code, TOC}` pair the thunk loads) and the Mac OS X ABI Function Call
  Guide, 32-bit PowerPC (r0, r2 and r12 are volatile, so the thunk may use them and need not save r2). The six words are
  our own encodings from the D, XL and XFX instruction formats of "PowerPC Microprocessor Family: The Programming
  Environments"; `tests/ppc-cfm/check_upp.c` compares them with the output of the toolchain's assembler. No binary was
  read or disassembled.
- `cfm_mixedmode.c`: "Inside Macintosh: PowerPC System Software", chapter 2 (Mixed Mode Manager): the ProcInfoType layout
  (Figure 2-6, "Procedure Information"), the ISA constants, and the descriptions of NewRoutineDescriptor,
  DisposeRoutineDescriptor and CallUniversalProc. A routine descriptor is the reverse thunk of `cfm_upp.c`. No binary
  was read or disassembled.
- `cfm_host_posix.c`: the POSIX manual pages of mmap, mprotect, dlopen, dlsym and atexit, and, for the cache flush,
  "PowerPC Microprocessor Family: The Programming Environments" (dcbst, icbi, sync, isync). No binary was read.
- `cfm_initblock.h` and `cfm_initblock.c`: "Inside Macintosh: PowerPC System Software", chapter 3 (Fragment Initialization Block, Fragment
  Location Record, Memory Location Record, Disk Location Record), a page Apple marks obsolete; the offsets are our arithmetic
  from it, pinned by the static assertions of the header. The values are GUESS L1. No binary was read.
- `cfm_file.c`, `cfm_main.c`, `launchcfmapp.c`: our own program flow; the MacBinary unwrap is `src/libpef/include/pef/macbinary.h`
  (shared with the host tools). Choices are GUESS L1, L3, L11, L13.
- `cfm_resfork.c` and `cfm_resource.c` (GUESS R1): the resource file format and the Resource Manager's calls from "Inside Macintosh: More
  Macintosh Toolbox", Resource Manager; where a MacBinary file keeps its resource fork from the MacBinary II Standard (the length at
  offset 87, the data fork padded to a multiple of 128 bytes, `src/libpef/include/pef/macbinary.h`); the routines are called as
  Darling's own CarbonCore declares them (`CoreServices/FileManager.h`, `CarbonCore/Resources.h`). Nothing of a sample's resources
  was read: the tests use forks made by hand. No binary was read.
- `cfm_call.s`: chapter 2 (Transition Vectors) and chapter 4 (calling conventions: r2 saved at 20(SP) by the caller, parameters in r3
  to r10, 16-byte alignment) of Mac OS Runtime Architectures, and the frame of the Mac OS X ABI Function Call Guide, 32-bit PowerPC.
  Its words are checked against the toolchain's assembler by `tests/ppc-cfm/check_call.c`, which holds our own encodings. No binary was
  read or disassembled.
- `cfm_native.c`, the Toolbox source (cfm_toolbox_source: the Carbon routines, the zone, CurApName, the scratch): the names are those that
  `cfm_toolbox.c` asks for, each documented in the Carbon references cited for its routine below; the images they are found in are the
  group of `cfm_libmap.c`, and the page layout is our own (GUESS N2, N3). The Zone record is Inside Macintosh: Memory, "Zone". The
  `dlsym(3)` and `mmap(2)` manual pages. No binary was read.
- `cfm_toolbox.c`, the Menu Manager calls (EnableItem, DisableItem, CheckItem, CountMItems): Inside Macintosh, "Macintosh
  Toolbox Essentials", Menu Manager, and the Carbon Menu Manager reference for the routines that replaced them
  (EnableMenuItem, DisableMenuItem, CheckMenuItem, CountMenuItems). Apple's public archive; no binary was read.
- `cfm_toolbox.c`, InvalRect and ValidRect: Inside Macintosh, "Macintosh Toolbox Essentials", Window Manager (both act on the
  update region of the window whose port is the current port), and the Carbon Window Manager reference for InvalWindowRect,
  ValidWindowRect and GetWindowFromPort. Apple's public archive; no binary was read.
- HIToolbox's Window Manager update-region family (CheckUpdate, BeginUpdate, EndUpdate, InvalRect, InvalRgn, ValidRect, ValidRgn,
  their WindowRef forms and the low-level routines): Inside Macintosh, "Macintosh Toolbox Essentials", Window Manager, "Updating
  the Content Region" and "Low-Level Routines", and the Carbon Window Manager reference. Apple's public archive; no binary was read.
- `cfm_toolbox.c`, the File, Desk and Standard File calls (GetVRefNum, OpenDeskAcc, StandardGetFile, StandardPutFile):
  Inside Macintosh: Files (GetVRefNum and the PBGetFCBInfo that it points to for more than the volume; the Standard File
  Package, its StandardFileReply record and "the other fields are valid only if sfGood is TRUE") and Inside Macintosh:
  Devices (the Desk Manager's OpenDeskAcc). The parameter block of PBGetFCBInfo is read off Darling's own Files.h. Apple's
  public archive; no binary was read.
- `cfm_toolbox.c`, the menu color, memory, font and text calls (GetMCInfo, SetMCInfo, DisposeMCInfo, ApplicationZone,
  LMGetApplLimit, LMGetCurApName, GetDefFontSize, MeasureText): Inside Macintosh, "Macintosh Toolbox Essentials" (the menu color
  information table and the three calls that copy, set and dispose of it; they are Darling's Menu Manager's), "Memory" (the Zone record, ApplicationZone, ApplLimit), "Files" (the low-memory global CurApName)
  and "Text" (GetDefFontSize, MeasureText and its charLocs array). Apple's public archive; no binary was read.
- `cfm_bridge.c`, the CarbonLib entries for LMGetCurApName and GetDefFontSize: the public Mac OS X 10.4u SDK
  (CarbonCore/LowMem.h and QD/Fonts.h) lists both calls in CarbonLib 1.0 and InterfaceLib 7.1.
- `cfm_toolbox.c`, the Scrap Manager calls (GetScrap, PutScrap, ZeroScrap): Inside Macintosh: More Macintosh Toolbox, Scrap Manager
  (the three calls, the length or negative result of GetScrap, noTypeErr), and the Carbon Scrap Manager reference for
  GetCurrentScrap, ClearCurrentScrap, GetScrapFlavorSize, GetScrapFlavorData and PutScrapFlavor, read off Darling's own
  Scrap.h and ScrapManager.c (including the new reference that a clear gives). Apple's public archive; no binary was read.
- `cfm_toolbox.c`, the Desk Manager and Delay (SystemTask, SystemClick, SystemEdit, CloseDeskAcc, Delay): Inside Macintosh: Devices, Desk
  Manager (the PowerPC bridge does not yet attach those calls to the 68K Device Manager), and Operating System Utilities (Delay and
  TickCount, a tick being 1/60 second). Apple's public archive; no binary was read.
- `cfm_toolbox.c`, GetWTitle, UpdateDialog and SetControlFontStyle: Inside Macintosh: Macintosh Toolbox Essentials (the Window
  Manager's GetWTitle, the Dialog Manager's UpdateDialog and DrawDialog) and More Macintosh Toolbox (the Appearance Manager's
  SetControlFontStyle and the ControlFontStyleRec), with the Carbon references for CopyWindowTitleAsCFString and SetControlData.
  Apple's public archive; no binary was read.
- `cfm_toolbox.c`, the Desktop Manager calls (PBDTAddAPPLSync, PBDTAddIconSync, PBDTFlushSync, PBDTCloseDown): Inside Macintosh: Files,
  Desktop Manager (the four calls on a desktop database that PBDTGetPath opens), with the answers of Darling's own CarbonCore for a
  database that is not open (FileManagerHFS.cpp) and the 24-byte parameter block header of its Files.h. Apple's public archive; no
  binary was read.
- `cfm_toolbox.c`, the Open Transport Priv names (InitOpenTransportPriv, CloseOpenTransportPriv, OTOpenEndpointPriv, OTCloseProviderPriv,
  OTAllocMemPriv, OTExitPatchPriv): Inside Macintosh: Networking With Open Transport (the public calls they stand behind) and
  Darling's own OSServices (OpenTransport.h, OTEndpoint.c, OTUtils.c) for the Carbon forms with a client context. The Priv names are
  not documented; they are read from the applications' import tables only (names, no code), and what they take is GUESS T22.
  No binary was disassembled.
- `cfm_codepool.c`: the pool of run-time code pages that `cfm_upp.c` had, moved out unchanged in behavior so that `cfm_gate.c` can
  share it. No binary was read.
- `cfm_gate.c` (the entry and the thunks of the bridge routines): the Mac OS X ABI Function Call Guide, 32-bit PowerPC (the frame: LR
  saved at 8(SP) of the caller, 24 bytes of linkage, room for 8 parameter words, 16-byte alignment; r3 to r10 carry the first eight
  words; r0, r11 and r12 are volatile). The words are our own encodings from the D, XL and XFX forms of "PowerPC Microprocessor
  Family: The Programming Environments"; `tests/ppc-cfm/check_gate.c` compares them with the output of the toolchain's assembler. No binary
  was read or disassembled.
- `cfm_native.c`: Darling's own QD framework (`src/frameworks/ApplicationServices/QD/include/QD/QD.h`: GetPort, GetQDGlobals*,
  InitCursor, SetPort, SetGWorld and the 2-byte packing of BitMap and Cursor), HIToolbox's SetPortWindowPort and SetPortDialogPort
  (`MacWindows.h`, `Dialogs.h`) and the dlsym(3) manual page. No binary was read.
- `tests/ppc-cfm/run_classic.c --gate` and `run_mixedmode.c --gate` run the words of `cfm_gate.c` (and the real `cfm_call.s` thunk) on the PowerPC
  interpreter of the harness, with the dispatch in the test's own process.
- `cfm_fragments.c` (GetSharedLibrary and FindSymbol on the library table, GUESS G1 to G3, G5, G6): Mac OS Runtime
  Architectures chapter 1 ("Closures", pp. 1-10 and 1-11; "Searching for Import Libraries", pp. 1-16 to 1-18) and chapter 3 ("Calling the Code Fragment
  Manager", "Releasing Fragments", "Getting Information About Exported Symbols", pp. 3-3 to 3-7); Inside Macintosh:
  PowerPC System Software, chapter 3, "Code Fragment Manager Reference" (GetSharedLibrary, FindSymbol, CloseConnection
  and their result codes, pp. 3-19 to 3-26). Both are Apple's public archive PDFs. No binary was read.
- CarbonCore's `CFMLoaderHook.c` and the PowerPC branch of `CodeFragments.cpp` (GUESS G4): the same two documents (the
  result codes and errName of GetSharedLibrary and FindSymbol, Str63 and Str255 names). No binary was read.
- `cfm_fragments_carbon.c` and the registration in `launchcfmapp.c`: glue between the table and CarbonCore's hook, no
  specification; `tests/ppc-cfm/check_constants.c` compares our constants with Darling's MacErrors.h and CodeFragments.h.
- `cfm_adapt.c`, `cfm_adapters.inc` and `cfm_callbacks.inc` (procedure-pointer parameters): the transition vector and the
  thunk are chapter 2 of Mac OS Runtime Architectures; which parameters take a procedure pointer is read by
  `tests/ppc-cfm/coverage/coverage.py` from the declarations in Darling's own headers, libc, libpthread and xnu's `sys/signal.h`
  (Apple's open sources, rung 1) and the SDK headers of the tree; the first adapted import comes from the container data of
  ssheven (`pefimports`). The values of SIG_DFL, SIG_IGN and SIG_ERR are those of `signal(3)`. Choices are GUESS A1 to A5. No
  binary was read or disassembled.
- `cfm_mm68k.c`, `cfm_m68k.c` (the run loop), `cfm_native_m68k.c`, `cfm_m68k_dyn.c`, `Classic/classic_trapcall.c` (task L5b, Mixed Mode from PowerPC to 68K
  and back): "Inside Macintosh: PowerPC System Software" chapter 2 (NewRoutineDescriptor, CallUniversalProc, procedure information of
  the Pascal, C, Think C and register-based conventions, the RoutineDescriptor record and the trap 0xAAFE), "Inside Macintosh: Operating
  System Utilities", Trap Manager (the trap word, the two tables, the dispatcher's registers and stack, the auto-pop bit), "Inside
  Macintosh" volume I for the Pascal stack slots, and the register and stack conventions of each trap from the generated trap list
  (`tools/classic-gen`, from the public Multiversal definitions); the 68K words of the tests are encoded from the instruction formats of
  the "M68000 Family Programmer's Reference Manual". GUESS M6 to M12. The register conventions of `_MemoryDispatch`
  (selectors and registers) are from the public "Inside Macintosh: Memory" (Virtual Memory Manager). No binary was read or
  disassembled; the PowerPC-side findings that fixed the main sound buffer and the structure-result convention came from running the
  launcher and from the "Mac OS X ABI Function Call Guide" (aggregate returns), and a third-party application's own 68K code was
  inspected only to find which trap and low-memory global it expected.

- `cfm_classic_absent.c` (the calls of subsystems that are not there: Edition Manager, serial, Communications Resource Manager, Disk
  Initialization, shutdown, Start Manager, ADB, Segment Loader and utility calls, DriverServicesLib, NameRegistryLib, PCILib): Inside
  Macintosh (Interapplication Communication, Devices, Files, Operating System Utilities), "Designing PCI Cards and Drivers for Power
  Macintosh Computers" and the result codes of `MacErrors.h`; GUESS PA1 to PA4. No binary was read or disassembled.
- `cfm_c_forms.c` (the C forms of InterfaceLib's calls): the declarations in the public Universal Interfaces (the headers of
  the QuickTime SDK); GUESS T30. No binary was read or disassembled.
- Exp1to3 and Exp1to6 of the Sound Manager (CarbonSound, `src/SoundCompression.cpp`), which an InterfaceLib import reaches through the
  CarbonSound image of the group (cfm_libmap.c, no bridge routine is needed: the arguments are words and pointers, and PowerPC code
  calls them as a PowerPC Mach-O function): Inside Macintosh: Sound, "Sound Manager Reference" (the routines, their parameters and
  the 128-byte state blocks), and the QuickTime developer documentation of the Sound Manager; the decoding is AudioToolbox's
  AudioConverter. GUESS T23 and T24. No binary was read or disassembled.
- Windows and dialogs in storage of the program (`cfm_records.c`): Inside Macintosh: Macintosh Toolbox Essentials ("The Window Record", "The Dialog
  Record", NewWindow, CloseWindow, NewDialog, CloseDialog, "The Event Record") and Imaging With QuickDraw (GrafPort, CGrafPort); the types of the
  parameters come from the declarations that the trap glue is generated from. GUESS WR1 to WR3. No binary was read or disassembled.

## InterfaceLib packages

The exports of InterfaceLib are added in six packages, each with files of its own, so that they can be worked on side by side.
Package N owns `cfm_pkgN.c` and `cfm_pkgN.h` (routines), `cfm_pkgN_rows.inc` (rows of `routines[]`), `cfm_pkgN_aliases.inc`
(old names), `cfm_pkgN_carbon.inc` (Carbon names it calls), `cfm_pkgN_GUESS.tsv` (the columns of `GUESS.tsv`, ids `KN-1`,
`KN-2`, ...) and `tests/ppc-cfm/check_pkgN.c`. Its sources are named in the head comment of `cfm_pkgN.c`.

- 1: Script Manager, Text Utilities (and their old names), Text Services Manager, Dictionary Manager
- 2: AppleTalk and Ethernet, Slot Manager
- 3: Power Manager, SCSI Manager, Data Access Manager, PPC Toolbox, Device Manager, Sound Driver
- 4: File Manager, Desktop Manager, Resource Manager
- 5: Memory Manager, virtual memory and caches, OS and Toolbox utilities, traps, Gestalt, Mixed Mode, Segment Loader, Code Fragment Manager
- 6: Window, Dialog, Control, Menu, Event and Desk Managers, Component, Translation and Help Managers, QuickDraw, fonts, printing, cursors, Sound Manager and input, Apple events

`cfm_applibs.c` (a program's own import libraries) follows Mac OS Runtime Architectures, chapter 1: the search for import
libraries, the version check, the code fragment resource and the order of initialization routines.
