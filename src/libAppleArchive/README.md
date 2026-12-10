<!-- Copyright (C) 2026 Lubos Dolezel -->

# Apple Archive decompression byte streams

`AADecompressionInputStreamOpen` opens a sequential, read-only `pbze` stream
over an existing `AAByteStream`. The reader uses Darling's
`compression_decode_buffer` for LZFSE blocks and returns stored blocks directly.
It validates the outer framing and bounds its working memory to one stored
and one decoded block. The declared block size is limited to 64 MiB. The
caller owns the source stream and closes it separately, after closing the
decompression stream.

This candidate supports zero flags and a worker count of zero or one, with
synchronous reads in both cases. It supports nonseekable input. A read may
return the remainder of one block as a short read. Zero-length reads do not
advance the decoder. Read through EOF to detect trailing records or truncated
payloads. Closing early releases the stream without validating unread data.
The candidate does not check for trailing bytes inside a codec payload beyond
what Darling's Compression API reports.

Other block codecs, unframed inputs, random-access decompression, and
parallelism are outside this candidate. Error codes, cancellation during a
blocking read, and defaults for unsupported options have yet to be verified
against macOS. The decompression layer returns the raw bytes to the entry decoder below.

## Archive entry decoding

`AADecodeArchiveInputStreamOpen` consumes raw `AA01` records from an existing
`AAByteStream`. For `pbze` archives, give it the decompression stream as input.
Close the archive decoder, decompression stream, and original source in that
order. Each retains only its own state.

Call `AAArchiveStreamReadHeader` with a null header handle to obtain a
caller-owned header, or pass an existing handle to update it on the next
successful read. Headers survive stream close. A read returns one for an
entry, zero at a record boundary at EOF, or a negative result on error.
Field getters expose the encoded header, key and type, unsigned integers,
strings, hash bytes, timestamps, and blob size and offset. A hash field is
metadata. The decoder does not authenticate or verify payload contents.

`AAArchiveStreamReadBlob` reads an entire requested count or reports an
error. It can read a blob in pieces and advance to the next matching key,
including repeated keys. Selecting a later blob skips intervening bytes.
Reading the next header discards remaining blobs in bounded chunks. The
decoder never allocates for a blob's declared size. Invalid headers,
overflowing blob totals, and truncated input fail the stream. Requests for
an absent or already passed blob, or a count beyond the remaining blob
size, fail without advancing it. The stream may have delivered earlier
valid entries or chunks before detecting later corruption.

The entry decoder supports zero flags, a null message callback, and
worker counts zero and one with synchronous reads. Legacy `YAA1`,
callback behavior, parallel decoding, extraction, archive output and
`AAArchiveStreamProcess` are outside the candidate. It reads paths and
link targets as ordinary metadata and performs no filesystem operations
on them. Exact macOS error codes and cancellation during blocked I/O
remain unverified. No Swift ABI is provided.

The declaration and sequencing evidence is Apple's public
`AAArchiveStream.h`, `AAHeader.h`, `AADefs.h`, `AAFieldKeys.h`, and
`AAEntryMessage.h` from the Xcode 26.6 SDK. The
[Apple Archive C API index](https://developer.apple.com/documentation/applearchive/apple-archive-functions)
lists the corresponding APIs. The field representation table uses
[libNeoAppleArchive's documented format](https://github.com/0xilis/libNeoAppleArchive/blob/c0c4306b43fdfb29c3395bd3793d9d19a1ea0323/docs/NeoAAFieldType.md),
[applearchive-cleanroom's black-box notes](https://github.com/mrowlinson/applearchive-cleanroom/blob/4229d4a8c871f739fd3e20318453f93010563c4e/spec/CLAUSES-DECODE-VIEWER.md),
and its Apple-generated fixtures. The parser and tests are independent
code. No third-party implementation or SDK headers are incorporated.

## Provenance and reuse assessment

The public C declaration follows Apple's
[AADecompressionInputStreamOpen reference](https://developer.apple.com/documentation/applearchive/aadecompressioninputstreamopen).
Framing follows the [compression_tool(1) manual](https://keith.github.io/xcode-man-pages/compression_tool.1.html#BLOCK_COMPRESSION_FILE_FORMAT).
The byte stream code was written independently. The existing Darling
Compression target supplies the codec. There are no new dependencies or
imported third-party sources.

- [applearchive-cleanroom](https://github.com/mrowlinson/applearchive-cleanroom/tree/4229d4a8c871f739fd3e20318453f93010563c4e)
  (0BSD, `4229d4a8`) documents black-box provenance. Its C decoder combines
  whole-input buffers, CLI diagnostics, and path-based filesystem extraction
  in `src/aad.c`. Importing the complete component would require disentangling
  those responsibilities to implement a bounded, composable byte stream.
- [libNeoAppleArchive](https://github.com/0xilis/libNeoAppleArchive/tree/c0c4306b43fdfb29c3395bd3793d9d19a1ea0323)
  (MIT, `c0c4306b`) exposes its own API and decompresses LZFSE AARs into memory
  as a whole. Its stream helper documents that path validation does not check
  symlinks. Reusing the whole extractor would require separate validation of
  path confinement, links, metadata and partial extraction behavior.

## Verification

`tests/applearchive-decompression.c` exercises the public byte stream API
with an independently framed two-block stream and a nonseekable source. It
also accepts two optional arguments, a `pbze` archive and its expected raw
bytes, for a byte-for-byte comparison. The Apple-generated
[`hello-lzfse.aar` and `hello-raw.aar` fixture pair](https://github.com/mrowlinson/applearchive-cleanroom/blob/4229d4a8c871f739fd3e20318453f93010563c4e/vectors/FIXTURES.md)
at commit `4229d4a8` exercises real LZFSE payloads. The fixtures are external
test data and are not vendored here. Run the existing
`tests/applearchive-file-streams.c` separately to check file stream behavior.

Local verification used the actual Darling Compression source and bundled
LZFSE reference codec. The reader and tests passed under ASan and UBSan with
the codec built under ASan. Instrumenting the codec with UBSan as well
reported unsigned-offset pointer arithmetic in its existing LZVN match-copy
loops (`lzvn_decode_base.c:452,458`). Both tests still completed in recovery
mode. The candidate does not change that decoder.

The sources cross-compiled to x86_64, arm64, and i386 Mach-O objects. The
x86_64 dylib linked locally with Darwin install name
`/usr/lib/libAppleArchive.dylib` and dependencies on `libSystem.B.dylib`
and `libcompression.dylib`. Guest runtime and native macOS parity remain
unverified for the decompression stream.


`tests/applearchive-entry-decoder.c` exercises both direct `AA01` input
and the layered `pbze` path. With no arguments it uses synthetic records
over pipes. Passing the `hello-raw.aar` and `hello-lzfse.aar` fixture
paths, in that order, also checks the Apple-generated directory and two
file records and their payload bytes. The test checks header reuse and
lifetime, duplicate and zero-length blobs, skipped payloads, and malformed
headers and truncation.

The entry test and both byte-stream regressions passed locally with ASan
and UBSan on the Apple Archive and Compression sources and ASan on the
existing LZFSE reference codec. The entry decoder also cross-compiled for
x86_64, arm64, and i386. The local x86_64 Mach-O link exported the implemented
C APIs and kept the parser and shared stream helpers hidden. No guest or
native macOS entry-decoder runtime test was performed.
