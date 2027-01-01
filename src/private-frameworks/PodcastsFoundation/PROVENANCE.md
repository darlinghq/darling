# PodcastsFoundation.framework Provenance (Wave 1A)

- **Origin**: Clean-room Darling implementation of `PodcastsFoundation.framework` Wave 1A (`821` target exports: `83` Objective-C classes, `268` C/ObjC constants, `52` C functions, and `418` Swift ABI symbols).
- **Inputs**: Required dynamic symbol names observed from missing symbol link/load demand. No disassembly, decompilation, Apple SDK headers, or `.swiftinterface` files were inspected.
- **Behavior**: Standard Foundation/`os.Logger`/Swift concurrency semantics for metrics tokens (`MetricsActionType`, `MetricsTargetID`, `MetricsPageID`, `MetricsTargetType`, `MetricsPageType`, `MetricsPageContext`, `MetricsWidgetContext`, `MetricsFieldRepresentable`), core models (`AdamID`, `StorageSpace`, `PriceType`, `MetadataSource`, `CropCode`, `EpisodeDownloadState`, `EpisodePlayState`, `EpisodeUserFilter`), playback & error models (`Podcasts`, `PlaybackRateHelper`, `OAuthSessionError`, `PodcastsPlaybackError`, `PlaybackErrorBehavior`), `os.Logger` categories, stdlib extensions (`BinaryFloatingPoint.safeInt64`, `Dictionary(probablyUniqueKeysWithValues:)`, `Sequence.uniqued(by:)`/`staggered()`, `AsyncSequence.onNext`, `Collection.concurrentMap`, duration formatting, `Result`), persistent-string conversions, `os_log_create` category helpers, and feature-flag readers.
- **Constant type notes (GUESS)**: `kMTAutoDownloadCellularModeOff`, `kMTAutoDownloadVideoDefault`, and `kMZKeyValueStorePlistFormatNetworkData` are exported as `NSString * const` placeholders pending runtime demand evidence for scalar types.
- **License**: GPL-3.0-only.

## Types that PodcastsUI names

`swift/TypesForPodcastsUI.swift` declares the types that signatures of PodcastsUI spell and that were missing. Kind and
nesting come from the names the Podcasts app's main executable imports. They hold nothing, and their cases and raw values
are ours (PodcastsUI/PROVENANCE.md).
