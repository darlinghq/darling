# Load-only libraries provenance

ManagedConfiguration, NewsKit, NewsUserEvents, SilexVideo, SilexWeb, SocialLayer, Weather (Mac Catalyst),
NewsDaemon, ProactiveEventTracker, ShareKit, TVAppServices, AppContainer, ASEProcessing,
GenerativeFunctionsFoundation, TokenGeneration, TokenGenerationCore (macOS PrivateFrameworks), and SoundAnalysis
(macOS Frameworks). The install paths come from the load commands of applications that link them and import no
required name from them. Nothing here follows public documentation.

| Fact | Status |
|---|---|
| Install paths, version `A` | from the import records (stock apps and Xcode 26 no-cache run `73t`) |
| Names of the libraries | none exported |
| NewsKit | other programs import names from them, they are still missing |
| GenerativeFunctionsFoundation, TokenGeneration, TokenGenerationCore | Xcode 26 imports weak symbols from them; none is required at load |
| Other names of the other libraries, including ShareKit, Weather and SoundAnalysis | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
