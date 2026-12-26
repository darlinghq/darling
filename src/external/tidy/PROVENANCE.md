# tidy provenance

- Source: https://github.com/apple-oss-distributions/tidy, tag `tidy-20.1` (commit 23863dcf3ef6), as the submodule `src/external/tidy/tidy`: HTML Tidy of 31 October 2006 with Apple's published changes. Nothing in it is changed here.
- Licence: W3C style, in `tidy.txt` of the submodule and in the file headers.
- Export list, install name and versions: `libtidy.exp` and `Configurations/libtidy.xcconfig` of the submodule.
- Build number 13694: what `tidyReleaseDate()` returns on macOS 26.7.3.
- Later releases of HTML Tidy do not fit: `TidyBuffer` has another layout there than in the header of the macOS SDK.
