project(native)

include(wrap_elf)
find_package(PkgConfig QUIET)

# libdbus is used by CLI-side components too: LaunchServices and usernoted
# (both in cli_gui_common) and iokitd talk to the host through this wrapper.
# Components load it through the shared loader in src/libdarlingdbus.
# OPTIONAL, because a host without libdbus-1 (a minimal server or cloud VM image) must still run them: the
# wrapper opened the library on the first call and aborted when it was missing, so iokitd died at startup
# and clients waited indefinitely for IOKit. darling_dbus_available() reports whether the host library
# loaded; the loader and iokitd check it before calling anything.
if (COMPONENT_cli OR COMPONENT_dev_gui_common OR COMPONENT_iokitd)
	set(CMAKE_INSTALL_DEFAULT_COMPONENT_NAME "cli_gui_common")

	wrap_elf(dbus libdbus-1.so OPTIONAL darling_dbus_available)
endif()

# The 68k engine of the classic Mac OS layer (src/startup/mldr/emu/m68k), for the PowerPC programs that run 68k code.
# Its library is installed next to libdarling-ppc.so, where dlopen_host finds it by its soname
# (src/startup/mldr/elfcalls/dlopen_host.c).
if (TARGET darling-m68k-elf AND DARLING_PPC)
	set(CMAKE_INSTALL_DEFAULT_COMPONENT_NAME "core")

	wrap_elf(darling-m68k $<TARGET_FILE:darling-m68k-elf>)
endif()

if (COMPONENT_gui)
	set(CMAKE_INSTALL_DEFAULT_COMPONENT_NAME "gui")

	wrap_elf(FreeType libfreetype.so)
	wrap_elf(jpeg libjpeg.so)
	wrap_elf(png libpng.so)
	wrap_elf(tiff libtiff.so)
	wrap_elf(gif libgif.so)
	wrap_elf(EGL libEGL.so)
	wrap_elf(fontconfig libfontconfig.so)
	wrap_elf(X11 libX11.so)
	# Gives the host library the UTF-8 character-type locale its input methods need.
	target_sources(X11 PRIVATE x11-locale.c)
	wrap_elf(Xext libXext.so)
	wrap_elf(XRandR libXrandr.so)
	wrap_elf(Xi libXi.so)
	wrap_elf(Xcursor libXcursor.so)
	wrap_elf(xkbfile libxkbfile.so)

	# Wayland stack: wayland-client, wayland-cursor and xkbcommon form an indivisible
	# unit used only by Cocotron's Wayland.backend. Only generate ELF wrappers if the
	# full stack is present on the build host to prevent wrapgen dlopen() failures.
	if (PKG_CONFIG_FOUND)
		pkg_check_modules(WAYLAND_CLIENT QUIET wayland-client>=1.20)
		pkg_check_modules(WAYLAND_CURSOR QUIET wayland-cursor)
		pkg_check_modules(XKBCOMMON QUIET xkbcommon)
	endif()

	if (WAYLAND_CLIENT_FOUND AND WAYLAND_CURSOR_FOUND AND XKBCOMMON_FOUND)
		wrap_elf(wayland-client libwayland-client.so)
		wrap_elf(wayland-cursor libwayland-cursor.so)
		wrap_elf(xkbcommon libxkbcommon.so)
	else()
		message(STATUS "native: skipping Wayland ELF wrappers (missing complete wayland-client>=1.20, wayland-cursor, xkbcommon stack)")
	endif()

	wrap_elf(cairo libcairo.so)
	# The host's libGL, behind OpenGL.framework: not at the public path of libGL.dylib,
	# which is a thin library re-exporting the framework (src/frameworks/OpenGL), so that
	# a caller that looks GL functions up there gets the framework's own entry points.
	wrap_elf(GL libGL.so)
	wrap_elf(GLU libGLU.so "System/Library/Frameworks/OpenGL.framework/Versions/A/Libraries")
endif()
