# CommunicationsFilter.framework provenance

There is no public documentation. The names come from the import records of applications that use the framework.
Behavior was observed by calling the functions with public types on macOS 26.7.3 (x86_64, hosted runners):
[run 52010533944](https://github.com/cristim/darling/actions/runs/52010533944),
[run 52015790157](https://github.com/cristim/darling/actions/runs/52015790157) (phone number objects),
[run 52023652263](https://github.com/cristim/darling/actions/runs/52023652263) (kinds and countries of strings),
[run 52025807338](https://github.com/cristim/darling/actions/runs/52025807338) (an earlier version of the test, also with a German home country).

| Fact | Status |
|---|---|
| Class name and keys of an item, its type, version and country | measured, read from its `description` |
| Stored text of an address | inferred, macOS does not show it in `description`; the word that stands there is Darling's own, [run 52053185513](https://github.com/cristim/darling/actions/runs/52053185513) (the test as it is now) |
| Country when the region of the locale is not a country, or there is none | a choice, `us`; with the region 419 the test [crashes on macOS](https://github.com/cristim/darling/actions/runs/52024247202) |
| Which strings are phone numbers, and their country | measured for the inputs of `tests/src/communicationsfilter.m`, the rule between them is inferred |
| Two items of the same string are equal, two without an address are not | measured |
| Equality of different strings, emails without regard to case | measured for the pairs of the test, run 52025807338 |
| Value of `CMFSyncAgentBlockListUpdated` | measured |
| When that notification is posted | unknown, never posted |
| Arguments and result of `CMFBlockListAddItemForAllServices` | takes an item; the result is unknown. There is no block list: it logs the call and returns 0 |
| `_DarlingCFPhoneNumberGetCountry` of CorePhoneNumbers | only in Darling, macOS gets the country in another way |
| Dylib versions `1.0.0`, 64-bit only | guess |
