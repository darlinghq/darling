# Classic desk accessories: implementation report

## Design

The new Device Manager lives beside the existing classic File, Event, Window, and Menu Manager adapters. It allocates the documented 48-entry unit table in the system heap, publishes `UTableBase` and `UnitNtryCnt`, and creates one 40-byte DCE per open `DRVR`. Resource IDs 0 through 47 are used as unit numbers, so the reference number is `-(ID + 1)` and the accessory's documented owned-resource calculation (`0xC000 + 32*ID + n`) follows directly.

Opening validates all five even routine offsets before calling code. The driver receives its parameter block in A0 and DCE in A1, with the result in D0. Open, prime, control, status, kill-I/O, and close are routed through the resource header; the resource handle remains locked when `dNeedLock` requests it. Existing sound and video driver paths retain precedence. The File Manager's existing immediate asynchronous model supplies the completion-routine equivalent of `jIODone` when an asynchronous call completes.

The Desk Manager builds on that Device Manager. It supports names both with and without a leading NUL, duplicate-open window selection, `goodBye`, `accEvent`, periodic `accRun`, accessory menus, and the five edit commands. Accessory windows are recognized both by their DCE window pointer and their negative `windowKind`; event calls consume events delivered to them, and `FindWindow` reports `inSysWindow`. `AddResMenu` delegates resource-chain enumeration to the Resource Manager and strips the optional leading NUL from displayed `DRVR` names.

A resource fork with one or more `DRVR` resources and no `CODE 0` is assigned a desk-host launch kind. The launcher supplies an inert jump-table entry solely to create the classic low-memory, heap, Toolbox, and 68K-engine environment. A native built-in shell initializes the Toolbox, constructs Apple/File/Edit menus, opens the first resource in map order, dispatches events and menu commands, and exits after the accessory window closes. Apple-menu selections reopen by displayed resource name, preserving resource-chain ordering. Launch Services recognizes these forks, including the documented stand-alone Finder types.

## Recorded choices

`GUESS.tsv` records the resource-ID-to-unit mapping, the synthetic A5 world, conservative rejection of malformed offsets, leading-NUL name handling, and the `MBarEnable` initial value. The PowerPC bridge's existing inability to attach a 68K resource driver to its Mixed Mode engine is now scoped explicitly instead of claiming that Darling has no desk accessories.

## Supplied accessory call audit

The supplied third-party accessory's driver contains calls to `Delay`, `SetCursor`, `Random`, `GlobalToLocal`, `SetPort`, `EraseRect`, `InvertRect`, `OffsetRect`, `CopyBits`, `NewWindow`, `DisposeWindow`, `SelectWindow`, `BeginUpdate`, `EndUpdate`, `NewMenu`, `DisposeMenu`, `AppendMenu`, `InsertMenu`, `DeleteMenu`, and `DrawMenuBar`. Every one has a served row in `trap-status.tsv`. The inspection was limited to identifying trap words and did not copy implementation code or resource data.

## Validation

The focused host tests exercise unit-table and DCE construction, open/prime/control/status/kill/close entry offsets, A0/A1 calling convention, `dNeedLock`, periodic scheduling, event and menu parameters, editing commands, duplicate opening, resource-map order, `goodBye`, shutdown, and broken-header rejection. The launch test covers a `DRVR`-only resource fork and the desk-host image. The authored assembly fixture builds into a stand-alone resource fork with the supplied 68K toolchain.

A real Darling GUI launch could not be run here. A colleague testing it should double-click a stand-alone accessory, verify its stripped name and Apple/File/Edit menus, exercise mouse, update, edit and accessory-owned menu commands, open it a second time to confirm window selection, and close both from its go-away box and the File menu. A multi-accessory suitcase should list every named `DRVR` in resource-map order and open its first entry initially.

## Known gaps

- The PowerPC InterfaceLib bridge still returns its former no-accessory results because it does not yet attach 68K `DRVR` code to the PowerPC process's Mixed Mode engine. Native 68K programs and stand-alone accessories use the implemented path.
- As with the existing classic File Manager adapter, asynchronous driver requests complete immediately rather than remaining on a hardware queue.
- Runtime GUI behavior remains to be verified in a real Darling session.
