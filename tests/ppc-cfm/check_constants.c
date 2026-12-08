/* SPDX-License-Identifier: GPL-3.0-only */
/* The numbers of LaunchCFMApp's connection table (cfm_fragments.h) against the ones Darling's CarbonCore declares
   (MacErrors.h, CodeFragments.h), which are what the caller of GetSharedLibrary and FindSymbol compares with. A compile
   check for the ppc guest: it has no code, and is built by tests/ppc-coreservices/build.sh, which has the Darling headers
   for ppc. */
#include <CarbonCore/CodeFragments.h>
#include <CarbonCore/MacErrors.h>

#include "cfm_fragments.h"

_Static_assert(CFM_FRAG_PARAM == paramErr && CFM_FRAG_CONNECTION == cfragConnectionIDErr
	&& CFM_FRAG_NO_SYMBOL == cfragNoSymbolErr && CFM_FRAG_NO_LIBRARY == cfragNoLibraryErr
	&& CFM_FRAG_NO_MEMORY == cfragNoPrivateMemErr && CFM_FRAG_LIB_CONN == cfragLibConnErr,
	"cfm_fragments.h's results are MacErrors.h's");
_Static_assert(CFM_LOAD_REFERENCE == kReferenceCFrag && CFM_LOAD_FIND == kFindCFrag
	&& CFM_LOAD_PRIVATE == kPrivateCFragCopy && CFM_ARCH_POWERPC == kPowerPCCFragArch
	&& CFM_ARCH_ANY == kAnyCFragArch && CFM_SYMBOL_TVECT == kTVectorCFragSymbol,
	"cfm_fragments.h's options, architectures and class are CodeFragments.h's");
