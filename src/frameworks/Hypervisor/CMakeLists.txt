# Hypervisor.framework — the hv_* API surface, backed by Linux KVM.
#
# arm64 only: the backend speaks the arm64 KVM ABI (ONE_REG, the in-kernel
# vGICv3 device, AArch64 system registers), and so does the Apple API this
# implements. Every other slice stays out of the build: the framework simply
# does not exist when arm64 is not one of DARLING_ARCHS.
#
# The sources are vendored in src/external/hypervisorframework — a plain
# directory, no submodule; this file gives them Darling's build rules and
# installs the public headers.

if (NOT "arm64" IN_LIST DARLING_ARCHS)
	return()
endif()

project(Hypervisor)

remove_sdk_framework(Hypervisor)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

set(HV_SUBMODULE "${CMAKE_SOURCE_DIR}/src/external/hypervisorframework")

# The host's <asm/kvm.h> describes the host architecture's KVM ABI. This
# backend is written against the arm64 one, so it compiles with the vendored
# UAPI subset instead — the same rule scripts/cross-build-linux.sh uses for
# cross builds.
include_directories("${HV_SUBMODULE}/vendor/linux-uapi")

# Only the arm64 slice, whatever else DARLING_ARCHS ask for.
set(DARLING_LIB_ARCHS arm64)

# hv_backend_linux.c keys on __linux__ to tell "the host can open /dev/kvm"
# apart from "this is the Xcode contract build". Darling's target triple is
# aarch64-apple-darwin20, but the guest runs on the Linux kernel and its
# open/ioctl reach the host, so the KVM backend is the right one here: the
# macro names the host, not the triple we compile for. The redefinition of
# _IOC that follows is the two ioctl ABIs meeting in one translation unit;
# every request this file issues goes to /dev/kvm and uses the Linux encoding.
set_source_files_properties("${HV_SUBMODULE}/Hypervisor/hv_backend_linux.c"
	PROPERTIES
		COMPILE_DEFINITIONS __linux__
		COMPILE_FLAGS "-Wno-macro-redefined"
)

add_framework(Hypervisor
	FAT
	CURRENT_VERSION
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		"${HV_SUBMODULE}/Hypervisor/hv_core.c"
		"${HV_SUBMODULE}/Hypervisor/hv_gic.c"
		"${HV_SUBMODULE}/Hypervisor/hv_backend_linux.c"

	DEPENDENCIES
		system
)

unset(DARLING_LIB_ARCHS)
