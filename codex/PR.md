# Summary

- Add a classic Device Manager for resource-based 68K drivers, including the unit table, DCE lifecycle, driver entry-point calls, immediate asynchronous completion, and driver-aware File Manager entry points.
- Implement the Desk Manager calls and route accessory events, periodic time, editing, owned menus, Apple-menu items, and window classification.
- Recognize stand-alone desk-accessory resource forks in the launcher and Launch Services, and run them in a built-in classic menu/event host.
- Add focused host tests and an authored 68K driver fixture covering DCE state, dispatch, timing, events, closure, resource-map opening, and malformed headers.

# Testing

- `cmake --build build/out --target classic_host_tests -j4`
- `ctest --test-dir build/out -R '^classic_' -E '^classic_tb$' --output-on-failure` (59/59 passed; `classic_tb` belongs to the separately built PEF test tree)
- Built the authored 68K fixture with `M68K_TC_PREFIX=./tc`.
- Syntax-checked the run-loop and driver sources with `CLASSIC_LATE_BIND` and `CLASSIC_RUN_LOOP` enabled.

The launcher was not run in a real Darling session in this environment.

# Provenance

The implementation was informed by the public Inside Macintosh Device Manager, Desk Manager, Menu Manager, Resource Manager, Window Manager, and Event Manager contracts. Public Multiversal interface descriptions were used for trap numbers and record layouts under their MIT licence. A supplied third-party accessory was inspected only to inventory its public Toolbox calls; no code or data was copied from it. No Apple binaries, Apple source, leaked material, or restricted source were inspected.
