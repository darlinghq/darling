#ifndef _MLDR_RPC_ARCH_H_
#define _MLDR_RPC_ARCH_H_

#include "loader.h"

// The architecture the calls to darlingserver name (resources/dserver-rpc-defs.h). darlingserver takes the task's
// from the exec check-in, and lays out the Mach messages it delivers (out-of-line memory and port descriptors) and
// the thread states it hands over to match. A guest this mldr runs makes those calls from its own libsystem_kernel,
// so its task has to be of the guest's architecture, not of the host's: an i386, ppc or x86_64 program run through
// the emulator backend checks in as such a task on an aarch64 host too. The includer provides the
// dserver_rpc_architecture_* enumerators (darlingserver/rpc.h).
static inline int mldr_rpc_architecture_of(const struct load_results* lr)
{
	if (lr->emulated_i386)
		return dserver_rpc_architecture_i386;
	if (lr->emulated_ppc)
		return dserver_rpc_architecture_ppc;
	if (lr->emulated_x86_64)
		return dserver_rpc_architecture_x86_64;
	if (lr->emulated_arm64)
		return dserver_rpc_architecture_arm64;
#if defined(__x86_64__)
	return dserver_rpc_architecture_x86_64;
#elif defined(__aarch64__)
	return dserver_rpc_architecture_arm64;
#else
#error Unsupported CPU architecture
#endif
}

#endif
