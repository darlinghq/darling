# CorePhoneNumbers.framework provenance

There is no public documentation. The names come from the import records of applications that use the framework.
Behavior was observed by calling the functions with public types on macOS 26.7.3 (x86_64, hosted runners):
[run 52015790157](https://github.com/cristim/darling/actions/runs/52015790157),
[run 52018520117](https://github.com/cristim/darling/actions/runs/52018520117),
[run 52019593184](https://github.com/cristim/darling/actions/runs/52019593184) (equality). The country calling codes are those of
ITU-T E.164. More US inputs were measured through `TUFormattedPhoneNumber` of TelephonyUtilities, which gives the same
formats: [run 52008022713](https://github.com/cristim/darling/actions/runs/52008022713),
[run 52015658142](https://github.com/cristim/darling/actions/runs/52015658142),
[run 52017309401](https://github.com/cristim/darling/actions/runs/52017309401).

| Fact | Status |
|---|---|
| Arguments and results of the five C functions, for the inputs of `tests/src/corephonenumbers.m` | [measured](https://github.com/cristim/darling/actions/runs/52021923230), the rules between them are inferred |
| Formats of US and Canadian numbers and of numbers that begin with +1 | measured |
| Formats after the international prefix 011 | macOS has them (`011 44 20 7946 0958`); here the digits have no spaces |
| Formats of other countries | macOS has them; here numbers that begin with + only get single spaces between their groups, the rest lose spaces and punctuation |
| International form of numbers of other countries without + | macOS has it; here it is nil |
| Equality of numbers of other countries | on macOS `02079460958` in `gb` equals `+442079460958`; here it does not, because the international form is missing |
| Country of a calling code that several countries share | measured for 1, 7, 39, 44, 61, 212, 358 and 379, a guess for others |
| `+800` gives the country `xt` | measured, not done here |
| Swift API of the framework (`PhoneNumber`, `FormatLocalization`, `FormatCompression`) | names from import records; wraps `CFPhoneNumberCreate` and `CFPhoneNumberCopyFormattedRepresentation` (no Apple binary or header inspected) |
| `_DarlingCFPhoneNumberGetCountry` | only in Darling, for CommunicationsFilter |
| Dylib versions `1.0.0`, 64-bit only | guess |
