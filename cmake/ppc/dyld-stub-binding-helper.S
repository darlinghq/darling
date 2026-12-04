/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Added to every library of the ppc slice (see cmake/darling_ppc.cmake).
 *
 * ld64 wants every 32-bit PowerPC Mach-O image to define dyld_stub_binding_helper, the routine
 * its lazy symbol pointers start out pointing at. Normally it comes from the C runtime start
 * files (dylib1.o), which Darling does not have for ppc. The libraries are linked with
 * -bind_at_load, so dyld binds every lazy pointer when the image is loaded and the helper is
 * never entered; if it ever is, trap instead of running off into whatever follows.
 *
 * The real lazy binding glue belongs with the ppc dyld/emulator integration.
 */
	.text
	.align 2
	.private_extern dyld_stub_binding_helper
	.globl dyld_stub_binding_helper
dyld_stub_binding_helper:
	trap
