# Load-only libraries provenance

ManagedConfiguration, NewsKit, NewsUserEvents, SilexVideo, SilexWeb, SocialLayer (Mac Catalyst), NewsDaemon,
ProactiveEventTracker, ShareKit and TVAppServices (macOS). The install paths come from the load commands of
applications that link them and import no name from them. Nothing here follows public documentation.

| Fact | Status |
|---|---|
| Install paths, version `A` | from the import records |
| Names of the libraries | none exported |
| NewsKit | another program imports names from it, they are still missing |
| Other names of the other libraries, including ShareKit | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
