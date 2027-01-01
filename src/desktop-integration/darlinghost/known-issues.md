# libdarlinghost known issues

- Exact port-count equality across connect/teardown stress holds on arm64, native and ASan. Under Rosetta 2 (x86_64
  host build on an arm64 Mac) the provider's port count wobbles by up to 4, with no trend over 12000 cycles, so the
  provider stress checks only bound its growth there. Cause: the port of an exited thread stays behind as a dead name until
  a later thread is created (12 threads created and joined leave 12 dead names, unchanged after 3 s; arm64 leaves none).
  To re-check on an Intel host when one is available.
- Interim launcher: until the base's machsrv has `--also`, `dh-run` hosts machsrv through its library (the
  test/seed_service.c pattern), because plain machsrv refuses check-in for an undeclared name.
- The host libSystem's bootstrap_check_in/bootstrap_look_up get kr 22 back from machsrv (src/startup/mldr/macos
  known-issues). The provider and the host-side client therefore use the raw messages in provider/dh_bootstrap_raw.c.
- A provider restart invalidates every running guest. Once the provider links AppKit, every host service it needs must
  be on machsrv's allowlist.
- A guest that floods the provider with malformed messages loses its connection, but it can connect again, and it can flood the service port,
  where there is no connection to end. Both slow down other guests' calls and, more so, their connects; nothing stops them.
