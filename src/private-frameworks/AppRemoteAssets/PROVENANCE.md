# AppRemoteAssets.framework provenance

There is no public documentation. The type, property, method, enum case, and conformance signatures come from the import
records of applications that link the framework. No Apple binary was inspected.

| Fact | Status |
|---|---|
| Swift type, property, method, enum case, and conformance signatures (`ArtifactFile`, `Artifact`, `AssetArtifacts`, `AssetKeyword`, `AssetMetadataType`, `ImageAssetMetadata`, `VideoAssetMetadata`, `VectorImageAssetMetadata`, `AssetThumbnail`, `Asset`, `AssetReference`, `AssetCollection`, `AssetCollectionReference`, `AssetFeed`, `AssetFeedReference`, `AssetFeedList`, `Page`, `AsyncPaginated`, `SearchFilters`, `SearchRequest`, `SearchResultItem`, `SearchResult`, `SearchQueryMatchAttribute`, `SearchSuggestion`, `AssetSearchService`, `FrameworkSecurityMode`, `DownloadPriority`, `ArtifactCacheRetrievalPolicy`, `ArtifactCacheStoragePolicy`, `ArtifactCacheOptions`, `DownloadStatus`, `DownloadStatusUpdates`, `ArtifactDownloader`, `AssetService`, `DeprecationError`, `Reference`) | demangled from application import records |
| Library evolution (`-enable-library-evolution`) | inferred from resilient enum case constructor (`FWC`) symbols |
| Offline in-memory catalog, pagination, keyword search, suggestion highlighting, and local file artifact downloader semantics | guess (thread-safe local implementations honoring `Task.checkCancellation()`) |
| Dylib versions `1.0.0`, 64-bit only | guess |
