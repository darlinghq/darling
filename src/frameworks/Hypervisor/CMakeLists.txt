# Hypervisor.framework — the hv_* API surface.
#
# Two 64-bit slices, each with the KVM backend for its architecture on the
# Linux host:
#
#   arm64    hv_backend_linux.c     — the arm64 KVM ABI (ONE_REG, the in-kernel
#            vGICv3 device, AArch64 system registers).
#   x86_64   hv_backend_linux_x86.c — the x86 KVM ABI (VMCS guest state,
#            registers, MSRs, XSAVE, the in-kernel irqchip).
#
# The backend files' guards are complements, so exactly one of them defines the
# backend interface on every slice; on macOS (no __linux__) hv_backend_macos.c
# provides the no-device harness for both slices instead. Hypervisor.framework
# never had a 32-bit slice, so i386 stays out.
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

# The host's <asm/kvm.h> describes the host architecture's KVM ABI, and this
# target builds both slices with one include path. The vendored UAPI subset
# selects the arm64 or x86 header by preprocessor (vendor/linux-uapi/asm/kvm.h
# redirects to vendor/linux-uapi-x86/ on __x86_64__), so it works for both
# slices regardless of the host's own headers.
include_directories("${HV_SUBMODULE}/vendor/linux-uapi")

# The 64-bit slices, whatever else DARLING_ARCHS asks for.
set(DARLING_LIB_ARCHS x86_64 arm64)

# Only the hv_* entry points carry HV_EXPORT (default visibility); the
# internal helpers (hv_backend_*, hv_vm_state, ...) stay out of the dylib's
# exported symbol table, matching Apple's symbol list.
set(HV_SOURCES
	"${HV_SUBMODULE}/Hypervisor/hv_core.c"
	"${HV_SUBMODULE}/Hypervisor/hv_gic.c"
	"${HV_SUBMODULE}/Hypervisor/hv_x86_core.c"
	"${HV_SUBMODULE}/Hypervisor/hv_backend_linux.c"
	"${HV_SUBMODULE}/Hypervisor/hv_backend_linux_x86.c"
	"${HV_SUBMODULE}/Hypervisor/hv_backend_macos.c"
)

set_source_files_properties(${HV_SOURCES}
	PROPERTIES
		COMPILE_FLAGS "-fvisibility=hidden"
)

# The _IOC redefinition the UAPI headers cause is the two ioctl ABIs meeting
# in one translation unit; every request these files issue goes to /dev/kvm
# and uses the Linux encoding.
set_source_files_properties(
	"${HV_SUBMODULE}/Hypervisor/hv_backend_linux.c"
	"${HV_SUBMODULE}/Hypervisor/hv_backend_linux_x86.c"
	PROPERTIES
		COMPILE_FLAGS "-fvisibility=hidden -Wno-macro-redefined"
)

add_framework(Hypervisor
	FAT
	CURRENT_VERSION
	VERSION ${FRAMEWORK_VERSION}

	SOURCES ${HV_SOURCES}

	DEPENDENCIES
		system
)

# Every backend keys on __linux__: the KVM ones to know the host can open
# /dev/kvm, the no-device one to know it is NOT the case where KVM takes over.
# Darling's target triple is *-apple-darwin20, but the guest runs on the Linux
# kernel and its open/ioctl reach the host, so the macro names the host, not
# the triple we compile for.
target_compile_definitions(Hypervisor PRIVATE __linux__)

unset(DARLING_LIB_ARCHS)
