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
decoder callbacks and parallel decoding are outside the input stream's
scope. It reads paths and link targets as metadata. The separate output
stream handles filesystem operations. Exact macOS error codes and cancellation during blocked I/O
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

## Archive extraction and processing

`AAExtractArchiveOutputStreamOpen` opens an existing destination directory.
`AAArchiveStreamProcess` transfers headers and ordered blob chunks and
returns the number of entries transferred. It borrows both streams.
Check both the process result and the output close result. Close the output,
decoder, decompressor (if present), and original source separately.

The sink supports directories, regular files with exactly one DAT blob, and
one optional XAT blob per entry. It restores ordinary permission bits and
modification times. An empty directory path or `.` is a root marker. The
decoder validates its XAT blob and leaves the caller's destination metadata
alone. Parents must already exist or be created by an earlier directory
entry. Existing leaf files and directory entries are rejected. Directory
permissions and modification times are applied in reverse creation order
at successful close. When an entry or transfer fails, completed files and
created directories may remain. Directory metadata may remain pending.

Each archive path component is resolved relative to an open directory
descriptor with symlink following disabled. Absolute paths, empty interior
components, dot components, parent traversal and embedded NULs are rejected.
A regular file is staged in a private directory and published through
`linkat` only after all of its data and supported metadata have been written.
File publication cannot overwrite an existing leaf, including a symlink or
hard link. Closing an incomplete, cancelled, or failed output stream
discards its staged file and reports an error. Deferred directory metadata
is applied only to the original device and inode. Use a destination under
the caller's control. The portable descriptor walk does not prevent an
unrelated process with directory write access from moving an opened
subdirectory while extraction is in progress.

XAT restoration follows the SDK's `AAEntryXATBlob.h` record format. The sink
buffers and validates each complete blob before making descriptor-based
`fsetxattr` calls. Attribute names and values are passed through unchanged.
A blob is limited to 64 MiB. Regular files are published only after both DAT
and XAT have completed, in the order declared in the header. Directory
xattrs go to the opened directory descriptor after the blob validates,
before deferred permission and modification-time updates. An OS failure
during restoration can leave earlier attributes on a newly created
directory.

The output's `AA_FLAG_IGNORE_EPERM` suppresses only EPERM from supported
metadata syscalls. Malformed blobs and other filesystem errors, including
EACCES and ENOTSUP, still fail. The sink rejects ACLs and other unsupported
blobs, special permission bits, nonzero file flags, links, link/clone
clusters, and special filesystem entries. Ownership, access time, creation
time, hash verification, multiworker extraction and output callbacks are
outside this subset.

Process callbacks receive the SDK's `AA_ENTRY_MESSAGE_PROCESS_EXCLUDE`
message with the current path and header before the entry reaches the sink.
Zero transfers the entry, a positive result skips it, and a negative result
aborts. The transfer still validates the framing of skipped payloads.
The extraction callback protocol, including mutable metadata, remains
unsupported. Native macOS error codes and callback parity are unverified.

The API and callback contracts follow the public Xcode 26.6 SDK
`AAArchiveStream.h`, `AAEntryMessage.h`, and `AAFlagSet.h`. The two
external extractors assessed below use path-based filesystem writes.
The 0BSD tool joins paths before extracting, and the MIT library's leaf
`O_NOFOLLOW` uses do not anchor every parent. Neither fits the
descriptor-relative sink and archive stream lifetime as a whole component.
No third-party implementation was imported.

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
and `libcompression.dylib`. The decompression and extraction tests passed in
x86_64 and i386 Darling guests, including extraction of the complete
Apple-generated LZFSE archive and restoration of its extended attributes.
Native macOS callback and error-code parity remain unverified.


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


### Extraction fixture verification

`tests/applearchive-extraction.c` accepts a fresh scratch directory and
the absolute path to the unmodified Apple-generated `hello-lzfse.aar`
fixture at `applearchive-cleanroom` commit `4229d4a8`. An optional third
argument accepts the previous projection without XAT as a regression case.

```sh
/absolute/build/applearchive-extraction "$(mktemp -d)" /absolute/fixtures/hello-lzfse.aar
```

The original fixture has one `com.apple.provenance` attribute on the
directory and on each of its two files. The test verifies the exact
11-byte value, file contents, and supported filesystem metadata. On Linux,
compile the extraction test with `-DAA_TEST_WRAP_FSETXATTR` and link with
`-Wl,--wrap=fsetxattr`. The test wrapper checks all three original
provenance writes and models an EPERM denial for that Darwin attribute.
Other attributes use real Linux descriptor-based xattr calls by default.
The host tests also inject EPERM, EACCES, ENOTSUP and EINVAL to verify the
error policy independently of filesystem configuration.

The synthetic suite covers both DAT/XAT orders, split and malformed blobs,
directory and file attributes, directory replacement, and failed or
incomplete writes. The fixture projection remains available through
`tests/applearchive-project-fixture.py`.

## Compression output streams

`AACompressionOutputStreamOpen` writes a `pbze` stream in the framing that
`AADecompressionInputStreamOpen` reads: LZFSE blocks of the given block size
(default 1 MiB, at most 64 MiB), each stored as it is when LZFSE does not make
it smaller. The caller owns the destination stream and closes it after the
compression stream, which flushes the last block. Only LZFSE, zero flags and a
worker count of zero or one are supported (other values fail with `ENOTSUP`).

`AACompressionOutputStreamOpenExisting` resumes writing to a stream that holds
such an output: the destination must support positioned reads, and a partial
last block is read back and rewritten with the new data. The behaviour of the
original for other algorithms, flags and the existing-stream case is not
verified against macOS.
