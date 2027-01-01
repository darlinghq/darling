# SPDX-License-Identifier: GPL-3.0-only
# Sourced by libsys.sh, multidylib.sh, corpora.sh, bundle.sh, run.sh and ci.sh, after ENGINES is set: the one place that says where the
# tests take their engines, guests and private libSystems from (each default under ENGINES, each overridable as the scripts document).
# PPC, as the scripts document it, names the ppc guest dir; the engine has a name of its own (PPC_ENGINE) and no override, so a PPC
# that a caller exported reaches every step with the one meaning.
X86="${X86:-$ENGINES/x86guest}"; I386="${I386:-$ENGINES/i386guest}"; PPCG="${PPC:-$ENGINES/ppcguest}"
ALIBC="${ARM64_LIBC:-$ENGINES/dyld/out/libc}"
X86_MULTI="${X86_MULTI:-$ENGINES/x86_64_multidylib}"; I386_MULTI="${I386_MULTI:-$ENGINES/i386_multidylib}"
PPC_MULTI="${PPC_MULTI:-$ENGINES/ppc_multidylib}"; M6="${M6:-$ENGINES/tests/mach_m6}"
LX="${LIBC_X86_64:-$ENGINES/tests/x86_64_libc}"; LI="${LIBC_I386:-$ENGINES/tests/i386_libc}"; LP="${LIBC_PPC:-$ENGINES/ppc_libc}"
CORPUS_X86_64="${CORPUS_X86_64:-$ENGINES/tests/x86_64_cli_corpus}"; CORPUS_I386="${CORPUS_I386:-$ENGINES/tests/i386_cli_corpus}"
CORPUS_PPC="${CORPUS_PPC:-$ENGINES/ppc_cli_corpus}"
LAUNCH="$ENGINES/dyld/out/test/launch"; DYLD="$ENGINES/dyld/out/test/dyld"; FEX="$ENGINES/fex/fex_host"; PPC_ENGINE="$ENGINES/ppc/build/ppcg_host"

# print_inputs: one line per engine and private libSystem a test can hand to a guest: path and the first 12 digits of its
# SHA-256, or "missing". Information only, nothing is compared.
print_inputs() {
	local e p
	for e in "launch:$LAUNCH" "dyld:$DYLD" "fex_host:$FEX" "ppcg_host:$PPC_ENGINE" \
		"libSystem arm64:$ALIBC/root/usr/lib/libSystem.B.dylib" "libSystem arm64 mach_m6:$M6/root/usr/lib/libSystem.B.dylib" \
		"libSystem x86_64:$X86/lib/libSystem.B.dylib" "libSystem i386:$I386/lib/libSystem.B.dylib" "libSystem ppc:$PPCG/lib/libSystem.B.dylib" \
		"libSystem x86_64 libc:$LX/lib/libSystem.B.dylib" "libSystem i386 libc:$LI/lib/libSystem.B.dylib" "libSystem ppc libc:$LP/lib/libSystem.B.dylib" \
		"libSystem x86_64 multidylib:$X86_MULTI/lib/libSystem.B.dylib" "libSystem i386 multidylib:$I386_MULTI/lib/libSystem.B.dylib" \
		"libSystem ppc multidylib:$PPC_MULTI/lib/libSystem.B.dylib" "libSystem x86_64 corpus:$CORPUS_X86_64/lib/libSystem.B.dylib" \
		"libSystem i386 corpus:$CORPUS_I386/lib/libSystem.B.dylib" "libSystem ppc corpus:$CORPUS_PPC/lib/libSystem.B.dylib"; do
		p="${e#*:}"
		if [ -f "$p" ]; then echo "ci: uses ${e%%:*} $p sha256 $(shasum -a 256 "$p" | cut -c1-12)"; else echo "ci: uses ${e%%:*} $p missing"; fi
	done
}
