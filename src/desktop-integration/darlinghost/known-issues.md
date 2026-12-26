# libdarlinghost known issues

- Exact port-count equality across connect/teardown stress holds on arm64, native and ASan. Under Rosetta 2 (x86_64
  host build on an arm64 Mac) the provider's port count wobbles by 1-3, with no trend over 12000 cycles: dead names and
  send rights trade places, so the stress checks only bound the count there. It is attributed to Rosetta's own port use.
  To re-check on an Intel host when one is available.
- Interim launcher: until the base's machsrv has `--also`, `dh-run` hosts machsrv through its library (the
  test/seed_service.c pattern), because plain machsrv refuses check-in for an undeclared name.
- The host libSystem's bootstrap_check_in/bootstrap_look_up get kr 22 back from machsrv (src/startup/mldr/macos
  known-issues). The provider and the host-side client therefore use the raw messages in provider/dh_bootstrap_raw.c.
- A provider restart invalidates every running guest. Once the provider links AppKit, every host service it needs must
  be on machsrv's allowlist.
