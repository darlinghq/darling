# ktrace.framework provenance

A placeholder with the names that Xcode imports from ktrace. No trace file is opened or written.

| Fact | Source |
|---|---|
| Framework name, bundle version `A`, `current_version` 676 | the SDK's `ktrace.tbd` |
| `compatibility_version` `1.0.0` | the SDK's `ktrace.tbd` has none, which means `1.0.0` |
| The nine function names and the class name `KtraceLoggingDataSource` | the imports of Xcode; also in the SDK's `ktrace.tbd` |
| Calls of `ktrace_file_create`, `ktrace_file_close`, `ktrace_chunk_size`, `ktrace_chunk_map_data`, `ktrace_chunk_unmap_data` | `tools/malloc_replay.cpp` of Apple's published libmalloc |
| Call of `ktrace_file_open`; that it returns `NULL` and sets `errno` when it fails | `tests/kdebug.c` of Apple's published xnu |
| Second parameter of `ktrace_file_open` | NOT KNOWN; the published caller passes `false` |
| First parameter of `ktrace_file_create` | NOT KNOWN; the published caller passes `NULL` |
| Parameters of `ktrace_file_iterate`, `ktrace_file_append_log_content_from_store` | NOT KNOWN; declared without any and ignored |
| Result types of `ktrace_file_close`, `ktrace_file_iterate`, `ktrace_file_append_log_content_from_store`, `ktrace_chunk_size`, `ktrace_chunk_tag`; parameter of `ktrace_chunk_tag` | GUESS |
| `open` and `create` return `NULL` with `ENOTSUP`; the other functions fail or do nothing | a choice for this placeholder |
| Superclass `NSObject` | GUESS |
| A method that is not known is logged and returns zero | Darling's `<darling-stub-forwarding.h>` |

No Apple library was inspected or run for this. The methods of the class are not known.

The SDK's `ktrace.tbd` lists more names. They are not provided, because Xcode was not seen to require them.
