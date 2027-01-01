# AppRemoteAssets.framework provenance

There is no public documentation. The type, property, method, enum case, and conformance signatures come from the import
records of applications that link the framework. No Apple binary was inspected.

| Fact | Status |
|---|---|
| Swift type, property, method, enum case, and conformance signatures (`ArtifactFile`, `Artifact`, `AssetArtifacts`, `AssetKeyword`, `AssetMetadataType`, `ImageAssetMetadata`, `VideoAssetMetadata`, `VectorImageAssetMetadata`, `AssetThumbnail`, `Asset`, `AssetReference`, `AssetCollection`, `AssetCollectionReference`, `AssetFeed`, `AssetFeedReference`, `AssetFeedList`, `Page`, `AsyncPaginated`, `SearchFilters`, `SearchRequest`, `SearchResultItem`, `SearchResult`, `SearchQueryMatchAttribute`, `SearchSuggestion`, `AssetSearchService`, `FrameworkSecurityMode`, `DownloadPriority`, `ArtifactCacheRetrievalPolicy`, `ArtifactCacheStoragePolicy`, `ArtifactCacheOptions`, `DownloadStatus`, `DownloadStatusUpdates`, `ArtifactDownloader`, `AssetService`, `DeprecationError`, `Reference`) | demangled from application import records |
| Library evolution (`-enable-library-evolution`) | inferred from resilient enum case constructor (`FWC`) symbols |
| `AssetService` and `AssetSearchService` calls throw `URLError.notConnectedToInternet`: there is no service behind them | guess |
| Pagination, and `ArtifactDownloader` returning an existing local file and failing with a `URLError` otherwise | guess |
| Dylib versions `1.0.0`, 64-bit only | guess |
