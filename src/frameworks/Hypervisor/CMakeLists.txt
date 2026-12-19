# Hypervisor.framework — the hv_* API surface.
#
# Two 64-bit slices, each with the backend its host can actually back:
#
#   arm64    hv_backend_linux.c — the arm64 KVM ABI (ONE_REG, the in-kernel
#            vGICv3 device, AArch64 system registers) on the Linux host.
#   x86_64   hv_backend_macos.c — no device: this tree has no x86 KVM
#            backend yet, so hv_vm_create reports HV_NO_DEVICE instead of
#            issuing ioctls the x86 kernel answers differently.
#
# The two files' guards are complements, so exactly one of them defines the
# backend interface on every slice. Hypervisor.framework never had a 32-bit
# slice, so i386 stays out.
#
# The sources are vendored in src/external/hypervisorframework — a plain
# directory, no submodule; this file gives them Darling's build rules and
# installs the public headers.

if (NOT DARLING_ARCHS MATCHES "x86_64|arm64")
	return()
endif()

project(Hypervisor)

remove_sdk_framework(Hypervisor)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

set(HV_SUBMODULE "${CMAKE_SOURCE_DIR}/src/external/hypervisorframework")

# The host's <asm/kvm.h> describes the host architecture's KVM ABI. The KVM
# backend is written against the arm64 one, so it compiles with the vendored
# UAPI subset instead — the same rule scripts/cross-build-linux.sh uses for
# cross builds.
include_directories("${HV_SUBMODULE}/vendor/linux-uapi")

# The 64-bit slices, whatever else DARLING_ARCHS asks for.
set(DARLING_LIB_ARCHS x86_64 arm64)

# The _IOC redefinition the UAPI headers cause is the two ioctl ABIs meeting
# in one translation unit; every request that file issues goes to /dev/kvm and
# uses the Linux encoding.
set_source_files_properties("${HV_SUBMODULE}/Hypervisor/hv_backend_linux.c"
	PROPERTIES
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
		"${HV_SUBMODULE}/Hypervisor/hv_backend_macos.c"

	DEPENDENCIES
		system
)

# Both backends key on __linux__: the KVM one to know the host can open
# /dev/kvm, the no-device one to know it is NOT the case where KVM takes over.
# Darling's target triple is *-apple-darwin20, but the guest runs on the Linux
# kernel and its open/ioctl reach the host, so the macro names the host, not
# the triple we compile for.
target_compile_definitions(Hypervisor PRIVATE __linux__)

unset(DARLING_LIB_ARCHS)
