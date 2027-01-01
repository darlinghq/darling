# libdbus: link-only (NSStatusItemNotifier, NSDBusMenu, DarlingPortalFileChooser are excluded from AppKit; other references abort by name).
library libdbus
install /usr/lib/native/libdbus.dylib
# version: Darling's tree sets none (libdbus is loaded through wrap_elf, native/CMakeLists.txt); 5.0.0 is not from a file. Only a Darling path uses this name, so 1.0.0 would do if nothing records it.
version 5.0.0 5.0.0
loadonly
claim ^(dbus_|DBUS_)
