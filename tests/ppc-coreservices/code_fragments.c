/* SPDX-License-Identifier: GPL-3.0-only */
/*
 * GetSharedLibrary and FindSymbol of CarbonCore's ppc slice (src/frameworks/CoreServices/src/CarbonCore/
 * CodeFragments.cpp), which answer through the loader a program registers. Built by build.sh in this directory; run
 * it in the guest: `darling shell <output>/ppc_code_fragments` prints a line for each check and "PASS". It does not
 * run LaunchCFMApp: it registers a loader of its own, which stands in for LaunchCFMApp's.
 * The i386 answer (unimpErr) is tests/src/code_fragments.c.
 */
#include <CarbonCore/CarbonCore.h>
#include <CarbonCore/CodeFragments.h>
#include <stdio.h>
#include <string.h>

#include "CFMLoaderHook.h"

static int failures;
#define CHECK(cond, ...) do { \
		int passed_ = (cond); \
		printf("%s: ", passed_ ? "ok" : "FAIL"); printf(__VA_ARGS__); printf("\n"); \
		if (!passed_) failures++; \
	} while (0)

// Pascal strings spelled out: the cross GCC has no \p escape (-fpascal-strings)
static const unsigned char kCarbonLib[] = "\x09" "CarbonLib", kNoSuchLib[] = "\x09" "NoSuchLib",
	kThing[] = "\x05" "Thing", kOther[] = "\x05" "Other";

static char connection_token, symbol_object;
static int get_calls, find_calls;
static uint32_t seen_arch, seen_options;
static char seen_name[300];

static int16_t stand_in_get(void *ctx, const char *name, uint32_t arch, uint32_t options, void **connection)
{
	get_calls++;
	snprintf(seen_name, sizeof seen_name, "%s", name);
	seen_arch = arch;
	seen_options = options;
	if (strcmp(name, "CarbonLib") != 0)
		return cfragNoLibraryErr;
	*connection = &connection_token;
	return noErr;
}

static int16_t stand_in_find(void *ctx, void *connection, const char *name, void **address, uint8_t *symbol_class)
{
	find_calls++;
	snprintf(seen_name, sizeof seen_name, "%s", name);
	if (connection != &connection_token)
		return cfragConnectionIDErr;
	if (strcmp(name, "Thing") != 0)
		return cfragNoSymbolErr;
	*address = &symbol_object;
	*symbol_class = kTVectorCFragSymbol;
	return noErr;
}

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);

	CFragConnectionID conn = (CFragConnectionID) 1;
	Ptr main_address = (Ptr) 1, address = (Ptr) 1;
	Str255 message;
	CFragSymbolClass cls = 0xEE;
	OSErr err;

	// No loader: what a plain Mach-O ppc program gets
	memset(message, 0xEE, sizeof message);
	err = GetSharedLibrary(kCarbonLib, kPowerPCCFragArch, kReferenceCFrag, &conn, &main_address, message);
	CHECK(err == cfragNoLibraryErr, "no loader: GetSharedLibrary is cfragNoLibraryErr (%d)", (int) err);
	CHECK(conn == NULL && main_address == NULL, "no loader: the connection and main address are cleared");
	CHECK(message[0] == 9 && memcmp(message + 1, "CarbonLib", 9) == 0, "no loader: errMessage names the library");
	err = FindSymbol((CFragConnectionID) 1, kThing, &address, &cls);
	CHECK(err == cfragConnectionIDErr && address == NULL && cls == 0xEE,
	      "no loader: FindSymbol is cfragConnectionIDErr, with no address (%d)", (int) err);
	err = GetSharedLibrary(kCarbonLib, kPowerPCCFragArch, kReferenceCFrag, NULL, NULL, NULL);
	CHECK(err == cfragNoLibraryErr, "NULL connID, mainAddr and errMessage are allowed (%d)", (int) err);

	// A registered loader
	struct cfm_fragment_loader loader = { NULL, stand_in_get, stand_in_find };
	__cfm_register_fragment_loader(&loader);
	err = GetSharedLibrary(kCarbonLib, kPowerPCCFragArch, kPrivateCFragCopy, &conn, &main_address, message);
	CHECK(err == noErr && get_calls == 1 && conn == (CFragConnectionID) &connection_token,
	      "registered: GetSharedLibrary reaches the loader and returns its connection (%d)", (int) err);
	CHECK(strcmp(seen_name, "CarbonLib") == 0 && seen_arch == kPowerPCCFragArch && seen_options == kPrivateCFragCopy,
	      "registered: with the name, the architecture and the options (%s)", seen_name);
	CHECK(main_address == NULL && message[0] == 0, "registered: no main address, errMessage empty");
	err = FindSymbol(conn, kThing, &address, &cls);
	CHECK(err == noErr && address == &symbol_object && cls == kTVectorCFragSymbol,
	      "registered: FindSymbol returns the address and the class kTVectorCFragSymbol (%d, %d)", (int) err, (int) cls);
	err = FindSymbol(conn, kOther, &address, &cls);
	CHECK(err == cfragNoSymbolErr && address == NULL, "registered: the loader's error comes back, with no address (%d)",
	      (int) err);
	err = GetSharedLibrary(kNoSuchLib, kPowerPCCFragArch, kReferenceCFrag, &conn, &main_address, message);
	CHECK(err == cfragNoLibraryErr && conn == NULL && message[0] == 9, "registered: a library it does not have (%d)",
	      (int) err);
	err = FindSymbol(conn, kThing, &address, NULL);
	CHECK(err == cfragConnectionIDErr, "registered: a connection that is not its own, and a NULL symClass (%d)", (int) err);

	// Taking it away again
	__cfm_register_fragment_loader(NULL);
	err = GetSharedLibrary(kCarbonLib, kPowerPCCFragArch, kReferenceCFrag, &conn, &main_address, message);
	CHECK(err == cfragNoLibraryErr, "unregistered again: cfragNoLibraryErr (%d)", (int) err);

	printf(failures == 0 ? "PASS\n" : "FAIL (%d failures)\n", failures);
	return failures != 0;
}
