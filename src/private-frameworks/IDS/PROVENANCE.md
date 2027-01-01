# IDS.framework provenance

There is no public documentation. The names come from the import records of applications that use the framework.
Behavior was observed by calling the functions with strings on macOS 26.7.3 (x86_64, hosted runners):
[run 52028147248](https://github.com/cristim/darling/actions/runs/52028147248), [run 52028527680](https://github.com/cristim/darling/actions/runs/52028527680) (also with a German home country).

| Fact | Status |
|---|---|
| Results of `IDSCopyRawAddressForDestination`, `IDSCopyIDForEmailAddress` and `IDSCopyIDForPhoneNumber` for the inputs of `tests/src/ids_addresses.m` | measured, the rules between them are inferred |
| National numbers of other countries than the US and Canada | macOS makes them international, here they stay as they are |
| Some words of seven to nine letters and digits, letters with accents | macOS makes `tel:+1876249123` of `urn:biz:123` and `tel:+14768712` of `group:12`, and removes accents; not copied |
| Home country when the region of the locale is not a country, or there is none | a choice, the US |
| `IDSCopyIDForAccount(NULL)` and `IDSCopyForDevice(NULL)` | measured |
| Their results for an account and a device | unknown, they log the call and return `NULL` |
| Text of the two constants | measured |
| When `IDSServiceAvailabilityDidChangeNotification` is posted | unknown, never posted |
| Superclass of the two classes | measured |
| Methods of the two classes | unknown, they are stubs that log every message that `NSObject` does not have |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
