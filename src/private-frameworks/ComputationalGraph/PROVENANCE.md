# ComputationalGraph.framework provenance

There is no public documentation. The type, protocol, associated type, method, and conformance signatures come from the
import records of applications that link the framework. No Apple binary was inspected.

| Fact | Status |
|---|---|
| Swift type, protocol, associated type, method, and conformance signatures (`FeatureKey`, `Feature`, `Features`, `Request`, `ReadableFeatureStoreType`, `ComputeUnits`, `ComputeServiceCachePolicyType`, `PackageType`, `ConfigurationType`, `ConfigurationManagerType`, `FeatureResolverType`, `PackageServiceType`, `FileStore`, `RetentionTokenVendor`, `ComputeServiceDataSettings`, `ComputeServiceSettings`, `RequestEventProcessorRegistry`, `ComputeService`, `ComputeService.Response`) | demangled from application import records |
| Library evolution (`-enable-library-evolution`) | inferred from resilient enum case constructor (`FWC`) symbols |
| `ComputeService.startup()` loading through the caller's managers, `ReadableFeatureStoreType` error types (`ComputationalGraphError`), and default protocol extension implementations | guess |
| `ComputeService.perform` throws `ComputationalGraphError.executionUnavailable`: no graph can be run | guess |
| Dylib versions `1.0.0`, 64-bit only | guess |
