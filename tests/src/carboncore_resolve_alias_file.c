// Copyright (C) 2026 Lubos Dolezel
//
// ResolveAliasFile, ResolveAliasFileWithMountFlags, FSResolveAliasFile, FSResolveAliasFileWithMountFlags, FSIsAliasFile and
// IsAliasFile: an alias file is resolved to the item its alias record names, with or without following chains, and a
// file that is not an alias is left as it is. The alias files are made here with NewAlias and a hand-built resource fork
// holding the alias record as 'alis' resource 0. The expected results were observed on macOS 10.14.4 (i386). Built with
// -fpascal-strings.
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/xattr.h>

#ifndef kIsAlias
#define kIsAlias 0x8000
#endif

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

#ifdef __LP64__
int main(void)
{
	printf("SKIP carboncore_resolve_alias_file (32-bit only)\n");
	return 0;
}
#else
static char g_dir[300];

static void pstr(Str255 out, const char* s) { out[0] = strlen(s); memcpy(out + 1, s, out[0]); }

static OSErr spec(const char* rel, FSSpec* s)
{
	char dir[600], leaf[300];
	Str255 ps;
	FSRef parent;
	FSCatalogInfo info;
	const char* slash = strrchr(rel, '/');

	if (slash) { snprintf(dir, sizeof dir, "%s/%.*s", g_dir, (int) (slash - rel), rel); snprintf(leaf, sizeof leaf, "%s", slash + 1); }
	else { snprintf(dir, sizeof dir, "%s", g_dir); snprintf(leaf, sizeof leaf, "%s", rel); }
	OSStatus e = FSPathMakeRef((const UInt8*) dir, &parent, NULL);
	if (e) return e;
	e = FSGetCatalogInfo(&parent, kFSCatInfoNodeID | kFSCatInfoVolume, &info, NULL, NULL, NULL);
	if (e) return e;
	// FSMakeFSSpec would take the slash that a leading colon becomes as the start of a POSIX path
	if (leaf[0] == ':')
	{
		char path[900];
		FSRef ref;
		snprintf(path, sizeof path, "%s/%s", dir, leaf);
		e = FSPathMakeRef((const UInt8*) path, &ref, NULL);
		return e ? e : FSGetCatalogInfo(&ref, kFSCatInfoNone, NULL, NULL, s, NULL);
	}
	pstr(ps, leaf);
	// a colon in the BSD name is a slash in the HFS name
	for (int i = 1; i <= ps[0]; i++)
		if (ps[i] == ':') ps[i] = '/';
	return FSMakeFSSpec(info.volume, info.nodeID, ps, s);
}

static void be32(unsigned char* p, unsigned v) { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v; }
static void be16(unsigned char* p, unsigned v) { p[0] = v >> 8; p[1] = v; }

// puts a resource fork with the one resource 'alis' 0 into the file
static void writeAliasFork(const FSSpec* a, AliasHandle h)
{
	long n = GetHandleSize((Handle) h);
	unsigned dataLen = 4 + n, mapOff = 256 + dataLen, total = mapOff + 50;
	unsigned char* f = calloc(1, total);
	FSRef r;
	char path[600];

	be32(f, 256); be32(f + 4, mapOff); be32(f + 8, dataLen); be32(f + 12, 50);
	be32(f + 256, n); memcpy(f + 260, *h, n);
	unsigned char* m = f + mapOff;
	memcpy(m, f, 16);
	be16(m + 24, 28); be16(m + 26, 50);
	be16(m + 28, 0);
	memcpy(m + 30, "alis", 4); be16(m + 34, 0); be16(m + 36, 10);
	be16(m + 38, 0); be16(m + 40, 0xFFFF); be32(m + 42, 0);
	CHECK(FSpMakeFSRef(a, &r) == noErr && FSRefMakePath(&r, (UInt8*) path, sizeof path) == noErr);
	CHECK(setxattr(path, "com.apple.ResourceFork", f, total, 0, 0) == 0);
	free(f);
}

static void setAliasFlag(const FSSpec* a)
{
	FInfo fi;
	CHECK(FSpGetFInfo(a, &fi) == noErr);
	fi.fdFlags |= kIsAlias; fi.fdType = 'alis'; fi.fdCreator = 'MACS';
	CHECK(FSpSetFInfo(a, &fi) == noErr);
}

static void mkalias(const char* alias, const char* target)
{
	FSSpec a, t;
	AliasHandle h = NULL;
	CHECK(spec(target, &t) == noErr);
	CHECK(spec(alias, &a) == fnfErr);
	CHECK(NewAlias(NULL, &t, &h) == noErr);
	FSpCreateResFile(&a, 'MACS', 'alis', smSystemScript);
	CHECK(ResError() == noErr);
	setAliasFlag(&a);
	writeAliasFork(&a, h);
	DisposeHandle((Handle) h);
}

// ResolveAliasFile of the file `rel`: the error, the name of the resulting spec and the flags
static OSErr resolve(const char* rel, Boolean chains, char* nameOut, Boolean* isFolder, Boolean* was)
{
	FSSpec s;
	OSErr e = spec(rel, &s);
	if (e != noErr && e != fnfErr) return e;
	e = ResolveAliasFile(&s, chains, isFolder, was);
	memcpy(nameOut, s.name + 1, s.name[0]);
	nameOut[s.name[0]] = 0;
	return e;
}

#define EXPECT(rel, chains, err, name, folder, aliased) do { \
	char n[300]; Boolean f = 7, w = 7; \
	OSErr e = resolve(rel, chains, n, &f, &w); \
	if (e != (err) || strcmp(n, name) || f != (folder) || w != (aliased)) { \
		printf("FAIL %s chains=%d: err=%d name=%s isFolder=%d wasAliased=%d, expected err=%d name=%s isFolder=%d wasAliased=%d\n", \
			rel, chains, (int) e, n, f, w, (int) (err), name, folder, aliased); g_failures++; } } while (0)

int main(void)
{
	char p[600];

	setbuf(stdout, NULL);
	snprintf(g_dir, sizeof g_dir, "/tmp/carboncore_resolve_alias.XXXXXX");
	if (!mkdtemp(g_dir)) return 1;
#define P(...) snprintf(p, sizeof p, __VA_ARGS__)
	P("%s/t.txt", g_dir); close(creat(p, 0644));
	P("%s/d", g_dir); mkdir(p, 0755);
	P("%s/d/inner.txt", g_dir); close(creat(p, 0644));
	P("%s/gone.txt", g_dir); close(creat(p, 0644));
	P("%s/go:ne", g_dir); close(creat(p, 0644));
	P("%s/:lead", g_dir); close(creat(p, 0644));
	P("%s/sym", g_dir); symlink("t.txt", p);
	P("%s/symd", g_dir); symlink("d", p);
	P("%s/symbad", g_dir); symlink("nothere", p);
	mkalias("a1", "t.txt");
	mkalias("a2", "a1");
	mkalias("a3", "a2");
	mkalias("ad", "d");
	mkalias("ainner", "d/inner.txt");
	mkalias("agone", "gone.txt");
	mkalias("achaingone", "agone");
	mkalias("aslash", "go:ne");
	P("%s/go:ne", g_dir); unlink(p);
	mkalias("alead", ":lead");
	P("%s/:lead", g_dir); unlink(p);
	P("%s/gone.txt", g_dir); unlink(p);
	P("%s/sym2a", g_dir); symlink("a1", p);
	mkalias("aloop2", "t.txt");
	mkalias("aloop1", "aloop2");
	{	// aloop2 now points back at aloop1
		FSSpec a, t; AliasHandle h = NULL;
		CHECK(spec("aloop2", &a) == noErr && spec("aloop1", &t) == noErr);
		CHECK(NewAlias(NULL, &t, &h) == noErr);
		writeAliasFork(&a, h);
		DisposeHandle((Handle) h);
	}
	{	// flagged as an alias file, with a resource fork but no 'alis' resource
		FSSpec a;
		CHECK(spec("noalias", &a) == fnfErr);
		FSpCreateResFile(&a, 'MACS', 'alis', smSystemScript);
		setAliasFlag(&a);
		// flagged as an alias file with no resource fork at all
		CHECK(spec("aflagdata", &a) == fnfErr);
		CHECK(FSpCreate(&a, 'MACS', 'alis', smSystemScript) == noErr);
		setAliasFlag(&a);
	}

	// A file that is not an alias is left as it is; a folder says so
	EXPECT("t.txt", true, noErr, "t.txt", 0, 0);
	EXPECT("t.txt", false, noErr, "t.txt", 0, 0);
	EXPECT("d", true, noErr, "d", 1, 0);
	EXPECT("d/inner.txt", true, noErr, "inner.txt", 0, 0);

	// An alias file is resolved to its target; without chains one step of the chain is taken
	EXPECT("a1", true, noErr, "t.txt", 0, 1);
	EXPECT("a1", false, noErr, "t.txt", 0, 1);
	EXPECT("a2", true, noErr, "t.txt", 0, 1);
	EXPECT("a2", false, noErr, "a1", 0, 1);
	EXPECT("a3", true, noErr, "t.txt", 0, 1);
	EXPECT("a3", false, noErr, "a2", 0, 1);
	EXPECT("ad", true, noErr, "d", 1, 1);
	EXPECT("ad", false, noErr, "d", 1, 1);
	EXPECT("ainner", true, noErr, "inner.txt", 0, 1);

	// A symbolic link counts as an alias file
	EXPECT("sym", true, noErr, "t.txt", 0, 1);
	EXPECT("symd", true, noErr, "d", 1, 1);
	EXPECT("sym2a", true, noErr, "t.txt", 0, 1);
	EXPECT("sym2a", false, noErr, "a1", 0, 1);

	// A missing target gives fnfErr
	EXPECT("nofile", true, fnfErr, "nofile", 7, 7);
	EXPECT("aloop1", true, fnfErr, "aloop1", 0, 1);   // a chain that never ends
	EXPECT("aloop1", false, noErr, "aloop2", 0, 1);
	// QUIRK pin (resolve_alias_file_quirk_dangling_link_counts): a link to nothing counts as followed, the spec is not changed
	EXPECT("symbad", true, fnfErr, "symbad", 0, 1);
	// QUIRK pin (resolve_alias_file_quirk_missing_target_spec): an alias file to a missing item changes the spec to name it
	EXPECT("agone", true, fnfErr, "gone.txt", 0, 0);
	EXPECT("agone", false, fnfErr, "gone.txt", 0, 0);
	EXPECT("aslash", true, fnfErr, "go/ne", 0, 0);
	{	// a name with a leading slash stays a name in the folder, not a POSIX path
		FSSpec s; Boolean f = 7, w = 7;
		CHECK(spec("alead", &s) == noErr);
		const SInt32 parent = s.parID;
		CHECK(ResolveAliasFile(&s, true, &f, &w) == fnfErr && s.parID == parent
			&& s.name[0] == 5 && memcmp(s.name + 1, "/lead", 5) == 0);
	}
	EXPECT("achaingone", true, fnfErr, "gone.txt", 0, 1);
	EXPECT("achaingone", false, noErr, "agone", 0, 1);
	// QUIRK pin (resolve_alias_file_quirk_no_alias_resource): an alias file without 'alis' 0 gives -1, one without a resource fork eofErr
	EXPECT("noalias", true, -1, "noalias", 0, 0);
	EXPECT("aflagdata", true, eofErr, "aflagdata", 0, 0);

	// The mount flags have no effect; the pointers must not be NULL
	{
		FSSpec s; Boolean f = 7, w = 7;
		CHECK(spec("a1", &s) == noErr);
		CHECK(ResolveAliasFileWithMountFlags(&s, true, &f, &w, kResolveAliasFileNoUI) == noErr && f == 0 && w == 1 && s.name[0] == 5);
		CHECK(spec("a1", &s) == noErr);
		CHECK(ResolveAliasFileWithMountFlags(&s, true, &f, &w, kResolveAliasTryFileIDFirst) == noErr && w == 1 && s.name[0] == 5);
		CHECK(spec("a1", &s) == noErr);
		CHECK(ResolveAliasFile(&s, true, NULL, NULL) == paramErr && s.name[0] == 2);
		CHECK(ResolveAliasFile(&s, true, NULL, &w) == paramErr);
		CHECK(ResolveAliasFile(&s, true, &f, NULL) == paramErr);
		CHECK(spec("t.txt", &s) == noErr);
		CHECK(ResolveAliasFile(&s, true, &f, NULL) == paramErr);
	}

	// The FSRef forms
	{
		const char* names[] = { "t.txt", "d", "a1", "a3", "ad", "agone", "sym", NULL };
		const char* want[] = { "t.txt", "d", "t.txt", "t.txt", "d", "agone", "t.txt" };
		int folder[] = { 0, 1, 0, 0, 1, 0, 0 }, aliased[] = { 0, 0, 1, 1, 1, 0, 1 }, err[] = { 0, 0, 0, 0, 0, fnfErr, 0 };
		for (int i = 0; names[i]; i++) {
			FSSpec s, out; FSRef r; Boolean f = 7, w = 7;
			CHECK(spec(names[i], &s) == noErr && FSpMakeFSRef(&s, &r) == noErr);
			OSErr e = FSResolveAliasFile(&r, true, &f, &w);
			char n[300];
			CHECK(e == err[i]);
			CHECK(FSGetCatalogInfo(&r, kFSCatInfoNone, NULL, NULL, &out, NULL) == noErr);
			memcpy(n, out.name + 1, out.name[0]); n[out.name[0]] = 0;
			if (strcmp(n, want[i]) || f != folder[i] || w != aliased[i]) {
				printf("FAIL FSResolveAliasFile(%s): name=%s isFolder=%d wasAliased=%d\n", names[i], n, f, w);
				g_failures++;
			}
		}
		FSSpec s; FSRef r; Boolean f = 7, w = 7;
		CHECK(spec("a3", &s) == noErr && FSpMakeFSRef(&s, &r) == noErr);
		CHECK(FSResolveAliasFile(&r, false, &f, &w) == noErr && w == 1);
		CHECK(FSGetCatalogInfo(&r, kFSCatInfoNone, NULL, NULL, &s, NULL) == noErr && s.name[0] == 2 && s.name[1] == 'a' && s.name[2] == '2');
		CHECK(spec("a1", &s) == noErr && FSpMakeFSRef(&s, &r) == noErr);
		CHECK(FSResolveAliasFileWithMountFlags(&r, true, &f, &w, kResolveAliasFileNoUI) == noErr && f == 0 && w == 1);
		CHECK(FSResolveAliasFile(&r, true, NULL, &w) == paramErr);
		CHECK(FSResolveAliasFile(&r, true, &f, NULL) == paramErr);
	}

	// FSIsAliasFile and IsAliasFile
	{
		const char* names[] = { "t.txt", "d", "a1", "ad", "sym", "symd", "symbad", "noalias", "aflagdata", "agone", NULL };
		int isAlias[] = { 0, 0, 1, 1, 1, 1, 1, 1, 1, 1 }, isFolder[] = { 0, 1, 0, 0, 0, 0, 0, 0, 0, 0 };
		for (int i = 0; names[i]; i++) {
			FSSpec s; FSRef r; Boolean a = 7, f = 7;
			CHECK(spec(names[i], &s) == noErr && FSpMakeFSRef(&s, &r) == noErr);
			CHECK(FSIsAliasFile(&r, &a, &f) == noErr);
			if (a != isAlias[i] || f != isFolder[i]) { printf("FAIL FSIsAliasFile(%s): alias=%d folder=%d\n", names[i], a, f); g_failures++; }
			CHECK(FSIsAliasFile(&r, &a, NULL) == paramErr);
			CHECK(FSIsAliasFile(&r, NULL, &f) == paramErr);
			a = f = 7;
			CHECK(IsAliasFile(&s, &a, &f) == noErr && a == isAlias[i] && f == isFolder[i]);
		}
	}

	{ char cmd[700]; snprintf(cmd, sizeof cmd, "rm -rf %s", g_dir); system(cmd); }
	if (g_failures) {
		printf("%d failure(s)\n", g_failures);
		return 1;
	}
	printf("PASS carboncore_resolve_alias_file\n");
	return 0;
}
#endif
