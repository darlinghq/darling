# HomeDataModel.framework provenance

There is no public documentation. The names come from the import records of Home. Kinds, superclasses and sizes were
measured by name with public runtime functions on macOS 26 (x86_64, hosted runner, Mac Catalyst):
[run 52216681696](https://github.com/cristim/darling/actions/runs/52216681696).

| Fact | Status |
|---|---|
| `DataModel` is a class with the superclass NSObject (`final` is a guess); the features are enumerations; `StateSnapshot` and `DefaultThermostatSPIAdapter` are structures | measured (except `final`) |
| `StateSnapshot`, its `UpdateType` and `Coverage` are hashable | measured |
| `ThermostatSPIAdapter` is not limited to classes; its requirements | measured; unknown |
| Names and types of the parameters | from the imported names |
| Domain and name of both feature flags | guess |
| Cases of the enumerations that Home does not import | unknown, missing |
| Which fields count when two snapshots are compared | guess: all that are kept (update type, home, coverages) |
| `debug_assert` returns the condition and logs when it does not hold | measured ([run 52516216889](https://github.com/cristim/darling/actions/runs/52516216889): `debug_assert(false)` evaluates message once and returns `false`; logging is a guess) |
| Subsystem and category of `modelLogger` | guess, our own |
| `sidebarRoomsSortOrder` lasts as long as the object | guess, macOS probably stores it with the home |
| There are no homes, so `DataModel` has no data | known difference, logged |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
