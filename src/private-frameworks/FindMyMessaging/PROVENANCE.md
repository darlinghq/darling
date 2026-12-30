# FindMyMessaging.framework provenance

There is no public documentation. The type and method signatures come from the import records of applications that link
the framework. No Apple binary was inspected.

| Fact | Status |
|---|---|
| Swift type and method signatures (`MessagingCapability.supportsBeaconSharingV3`, `MessagingCapability: Equatable`, `Destination.init?(string:)`, `Destination: CustomStringConvertible`, `QueryController.init(serviceName:)`, `QueryController.isRegistered(destination:)`, `QueryController.destinationHasCapabilityWithDataReloadIfRequired(destination:capability:)`) | demangled from application import records |
| Library evolution (`-enable-library-evolution`) | inferred from resilient enum case constructor (`FWC`) and dynamic async dispatch thunk (`FTjTu`) symbols |
| Whitespace trimming in `Destination.init?(string:)` | guess |
| `isRegistered` returns `false`; the capability query throws `NSFeatureUnsupportedError`, as there is no messaging service | guess |
| Dylib versions `1.0.0`, 64-bit only | guess |
