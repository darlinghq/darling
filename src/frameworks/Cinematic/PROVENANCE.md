# Cinematic

Only `CNAssetSpatialAudioInfo` and `CNSpatialAudioRenderingStyle`.

Sources: Apple's public documentation of Cinematic (developer.apple.com/documentation/cinematic),
WWDC25 session 251 (public transcript: spatial audio is first order ambisonics, ACN/SN3D), and
black-box observation through public API on macOS 26. No SDK headers, interface files or binaries.

Behaviour in Darling:

- One library serves macOS and Mac Catalyst: the framework path under `/System/iOSSupport` is a link to it.
- Spatial audio is recognised by an audio track with the HOA ACN SN3D four channel layout, next to a
  stereo track and a metadata track, whose contents are not examined. AVFoundation gives the tracks of a file no channel layout and describes no APAC track, so every
  file is reported as having none.
- `audioMix(effectIntensity:renderingStyle:)` returns a mix that does not change the sound.
- The test's path for an asset with spatial audio has not run yet.

Missing from the class: `isSupported`, `defaultEffectIntensity`, `defaultRenderingStyle`,
`spatialAudioMixMetadata`, `assetReaderOutputSettings(for:)`, `assetWriterInputSettings(for:)` and
`checkIfContainsSpatialAudio(asset:completionHandler:)`.

Missing from the framework: everything else, such as asset and composition info, rendering sessions,
scripts, detections, decisions, object tracking and `CNCinematicError`.
