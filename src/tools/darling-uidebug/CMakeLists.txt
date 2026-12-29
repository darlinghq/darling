# Copyright (C) 2026 Lê Đình Quốc Hưng @bobbyshop-vui
project(darling-uidebug)

# Debugging aid for AppKit applications: an injectable inspector library and its command line client.
# Only the public AppKit, Foundation, QuartzCore and CoreGraphics APIs are used. Modern runtime, 64-bit only.
set(DYLIB_INSTALL_NAME "/usr/lib/libdarlinguidebug.dylib")
set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

add_darling_library(darlinguidebug SHARED
	src/uidebug_main.m
	src/uidebug_util.m
	src/uidebug_inspect.m
	src/uidebug_snap.m
	src/uidebug_act.m
	src/uidebug_trace.m
	src/uidebug_highlight.m
	src/uidebug_crash.m
)
target_link_libraries(darlinguidebug system Foundation AppKit QuartzCore CoreGraphics ImageIO)
install(TARGETS darlinguidebug DESTINATION libexec/darling/usr/lib)

add_darling_executable(darling-uidebug darling-uidebug.c)
target_link_libraries(darling-uidebug system)
install(TARGETS darling-uidebug DESTINATION libexec/darling/usr/bin)

# A small AppKit program with visible, hidden and transparent controls for trying the commands.
add_darling_executable(darling-uidebug-testapp tests/testapp.m)
target_link_libraries(darling-uidebug-testapp Foundation AppKit)
set_target_properties(darling-uidebug-testapp PROPERTIES EXCLUDE_FROM_ALL TRUE)
