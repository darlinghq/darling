# Copyright (C) 2026 Lubos Dolezel

# Host tests of ld64. The other tests of this directory are run by hand.
if (DARLING_PPC)
	add_test(NAME ld64_ppc_text_relocations
		COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/ppc-text-relocations.sh
			${DARLING_PPC_LD}
			${DARLING_PPC_TOOLCHAIN}/bin/${DARLING_PPC_TRIPLE}-as)
endif ()
