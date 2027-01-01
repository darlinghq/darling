# libxpc, object part, arm64

The objects of Darling's libxpc (`darlinghq/darling-libxpc` at Darling's pin), built as `/usr/lib/system/libxpc.dylib` for arm64, and nothing that talks to another process.

## What is real

Strings, int64, uint64, double, bool, date, uuid, data, null, arrays, dictionaries, error objects, type objects, `xpc_retain`, `xpc_release`, `xpc_copy`, `xpc_equal`, `xpc_hash`, `xpc_copy_description`, `xpc_get_type`, and the private helpers they use. They are the sources of the pin, unchanged. `xpc_dictionary_create_reply` gives NULL for a dictionary that did not come over a connection, as on macOS.

## What is a stub (`loud.c`, `connection_shim.m`)

- `xpc_connection_create_mach_service` answers NULL, on purpose. A real connection to a service name would reach the service of the host (the pasteboard service has the name of the Mac's own), and the guest would read and change the host's clipboard. With NULL, CoreFoundation's CFPasteboard uses its own store inside the process, so the clipboard of a guest stays inside the guest.
- Every other connection call, `xpc_main`, the transaction calls, the endpoint calls (`xpc_endpoint_create*`) and `xpc_fd_create` and `xpc_fd_dup` end the program with their name.
- The classes of connections, file descriptors and endpoints exist as types only, so `xpc_get_type` and the `_xpc_type_*` symbols are right.
- The library imports no `bootstrap_look_up`, no `mach_msg` and no launchd call. The Mach calls left (`mach_port_allocate`, `mach_port_insert_right`, `mach_port_mod_refs`, `mach_port_get_refs`, `mach_vm_*`, `mach_make_memory_entry_64`) keep port rights and memory of the process and send nothing.
- `os_object_root.m` defines the class `OS_object`. The libdispatch of this build has no Objective-C, so the class is not there. If a libdispatch that exports it is used later, one of the two has to go.

## How to run

`FW_BASE=... LIBXPC_SRC=... ENGINES=... ./run_guest_xpc.sh [WORKDIR]`. `FW_BASE` holds `lib/` (with `libSystem.tbd` and frameworks), `root/usr/lib`, `sdk/` (a Darling-only header tree) and `launch/` (`make_root.sh`, `first_window.sh`); `LIBXPC_SRC` is a checkout of the source at the pin; `ENGINES` holds the launcher and dyld builds. It builds the library (`build.sh OUTDIR`), makes a fresh private root of copies, puts the new library into that root only, and runs `guest_xpc` (38 checks) and `guest_pasteboard` (16 checks) without a window, each under a time limit.

The pasteboard guest needs a CoreFoundation and an ICU build that are not part of this change.
