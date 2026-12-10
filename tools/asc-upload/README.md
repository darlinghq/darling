<!-- Copyright (C) 2026 Lubos Dolezel -->

# App Store Connect IPA upload

Run this opt-in helper on the Linux host after exporting an iOS IPA with App Store
distribution signing. It uses Python 3.9 or later and its standard library,
including TLS and MD5 support. It runs independently of Darling's guest,
`altool`, and the build system.

Use the App Store Connect app's resource ID (the numeric Apple ID in App
Information) for the app matching the IPA's bundle identifier. Supply a fresh
[App Store Connect JWT](https://developer.apple.com/documentation/appstoreconnectapi/generating-tokens-for-api-requests)
with access to that app and permission to upload builds. The helper reads one
token line from stdin. Pipe it from an existing signer or redirect stdin from
an already protected token file. The examples below use a protected file.

```sh
python3 tools/asc-upload/asc_upload.py upload --app-id 1234567890 /path/to/Export.ipa < /secure/asc.jwt
python3 tools/asc-upload/asc_upload.py status BUILD_UPLOAD_ID < /secure/asc.jwt
```

The upload extracts the two version strings from the top-level app's
`Info.plist`. It creates a build upload and prints its ID, reserves a single
`ASSET` file of type `com.apple.ipa`, then validates that the returned PUT
ranges cover the whole IPA exactly once. It streams those ranges over HTTPS
using the prescribed request headers and commits the file with a whole-file
MD5 checksum. The bearer token goes only to Apple's API. Redirects fail, and
output is limited to IDs, recognized states, and local error summaries.

The status command reads the **build upload ID** printed by the upload, with
one request by default. Upload waits up to 120 seconds for processing by
default. Set `--wait-seconds 0` for one read after commit, or pass a positive
wait budget to either command. Polling intervals are up to 15 seconds and the
last HTTP request can extend beyond the wait budget.

| Exit code | Meaning |
| --- | --- |
| 0 | Build upload reached `COMPLETE`. |
| 1 | Upload or status request failed, or Apple reported `FAILED`. |
| 2 | Build upload is still `AWAITING_UPLOAD` or `PROCESSING`, or CLI usage was invalid. |

Keep the IPA unchanged during transfer. Signing and validation are up to the
export workflow and Apple. The token must still be valid at commit time, so
very slow transfers can outlast it. Use a fresh token with `status` if
processing takes longer. Transfers are sequential and fail on the first
error. There is no automatic retry, resume, or deletion of partial uploads.
If a request fails after creation, use the printed ID to check state before
trying again. App Store Connect shows server-side diagnostics. The helper's
scope ends at build upload and processing status.

## Local verification

```sh
python3 -B -m unittest discover -s tools/asc-upload -v
```

The tests use a generated IPA-shaped ZIP, a dummy token, and distinct
loopback servers for the API and storage traffic. They replace only the
connection constructor, so the HTTP requests and byte streams are exercised
locally. A real App Store Connect upload has yet to be verified.

## Provenance

Request and response shapes follow Apple's
[OpenAPI 4.6.1 specification](https://developer.apple.com/sample-code/app-store-connect/app-store-connect-openapi-specification.zip).
Apple's [Build Uploads reference](https://developer.apple.com/documentation/appstoreconnectapi/build-uploads)
and [WWDC25 walkthrough](https://developer.apple.com/videos/play/wwdc2025/324/#t=410)
describe the single-file sequence and processing states. The
[asset upload guide](https://developer.apple.com/documentation/appstoreconnectapi/uploading-assets-to-app-store-connect)
documents the storage URL handling and hexadecimal whole-file MD5 convention.
x86sim's upload workflow at `1499351a` informed scope. The helper and fixtures
were written independently from the public contract. No restricted material
was used, and no third-party code was incorporated.
