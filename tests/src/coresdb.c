// CFLAGS: -framework CoreFoundation
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#include <CoreFoundation/CoreFoundation.h>
#include <dlfcn.h>
#include <errno.h>
#include <mach-o/loader.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static const char *const kDefaultPath =
	"/System/Library/PrivateFrameworks/CoreSDB.framework/Versions/A/CoreSDB";
static const char *const kIdSuffix = "/CoreSDB.framework/Versions/A/CoreSDB";
static const char *const kLibSystemPath = "/usr/lib/libSystem.B.dylib";
static const char *const kCFPaths[] = {
	"/System/Library/Frameworks/CoreFoundation.framework/Versions/A/CoreFoundation",
	"/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation",
};
struct cfstring_expect { const char *sym; const char *value; };
static const struct cfstring_expect kStrings[] = {
	{ "kCSDBRecordErrorDomain", "CSDBRecord" },
	{ "kCSDBRecordSQLiteErrorDomain", "CSDBRecordSQLite" },
};
/* Present via dlsym only; NEVER dereference fields. */
static const char *const kMethodTables[] = { "CSDBDataMethods", "CSDBIntegerMethods", "CSDBStringMethods" };
static const char *const kStubFuncs[] = {
	"CSDBCheckResultWithStatement", "CSDBCreateDirectoriesToPath", "CSDBCreateDirectoriesToPathWithOwnership",
	"CSDBCreateThreadedRecordStore", "CSDBCreateThreadedRecordStoreWithQOSClass",
	"CSDBCreateThreadedRecordStoreWithQOSClassAndLookAsideBufferConfig", "CSDBCreateUTF8StringFromCFString",
	"CSDBDatabasePassesIntegrityCheckAtPath", "CSDBDefaultCorruptedDatabaseHandler", "CSDBDeregisterReconnectBlockWithIdentifier",
	"CSDBGenerateInClauseForCount", "CSDBGetCorruptDatabaseHandler", "CSDBGetLastSQLCommands", "CSDBGetMobileUserDirectory",
	"CSDBGetMobileUserGID", "CSDBGetMobileUserUID", "CSDBLogLastCommandsForError", "CSDBPerformBlock", "CSDBPerformBlockAfterDelay",
	"CSDBPerformLocked", "CSDBPerformLockedSectionForConnectionForReading", "CSDBPerformLockedSectionForConnectionForWriting",
	"CSDBPerformLockedSectionForDatabase", "CSDBPerformLockedSectionForQueryForReading", "CSDBPerformLockedSectionForQueryForWriting",
	"CSDBPerformLockedSectionForRecordStore", "CSDBPerformLockedSectionForRecordStoreWithoutInitialize",
	"CSDBPerformLockedSectionUsingSpinLock", "CSDBPerformLockedSectionUsingUnfairLock", "CSDBPerformUnlocked",
	"CSDBPerformUnlockedSectionForConnectionForReading", "CSDBPerformUnlockedSectionForConnectionForWriting",
	"CSDBPerformUnlockedSectionForDatabase", "CSDBPerformUnlockedSectionForQueryForReading",
	"CSDBPerformUnlockedSectionForQueryForWriting", "CSDBPerformUnlockedSectionForRecordStore", "CSDBPushLastSQLCommand",
	"CSDBRecordCopyChangedProperties", "CSDBRecordCopyProperty", "CSDBRecordCreate", "CSDBRecordCreateCopy", "CSDBRecordDestroy",
	"CSDBRecordGetClass", "CSDBRecordGetID", "CSDBRecordGetProperty", "CSDBRecordGetPropertyDescriptor", "CSDBRecordGetSequenceNumber",
	"CSDBRecordGetStore", "CSDBRecordGetTypeID", "CSDBRecordIndexOfPropertyNamed", "CSDBRecordInitializeProperty",
	"CSDBRecordInvalidateRecord", "CSDBRecordIsFull", "CSDBRecordIsPendingAdd", "CSDBRecordIsPendingChange",
	"CSDBRecordIsPendingDelete", "CSDBRecordMarkChanged", "CSDBRecordMarkPropertyChanged", "CSDBRecordSaveStore",
	"CSDBRecordSetProperty", "CSDBRecordShow", "CSDBRecordStoreAddExistingRecord", "CSDBRecordStoreAddRecord",
	"CSDBRecordStoreCopyAddedRecords", "CSDBRecordStoreCopyChangedRecords", "CSDBRecordStoreCopyDeletedRecordIDsOfClass",
	"CSDBRecordStoreCopyInstanceOfClassWithUID", "CSDBRecordStoreCopyValueForProperty", "CSDBRecordStoreCreateColumnList",
	"CSDBRecordStoreCreateColumnListFromRecordDescriptor", "CSDBRecordStoreCreateColumnListWithAliasAndExtraColumns",
	"CSDBRecordStoreCreateDistinctColumnList", "CSDBRecordStoreCreateJoinableSelectPrefixFromRecordDescriptor",
	"CSDBRecordStoreCreateReadColumns", "CSDBRecordStoreCreateSelectPrefix", "CSDBRecordStoreCreateSelectPrefixFromRecordDescriptor",
	"CSDBRecordStoreCreateSelectPrefixFromRecordDescriptorWithAdditionalColumn",
	"CSDBRecordStoreCreateSelectPrefixFromRecordDescriptorWithAdditionalColumns",
	"CSDBRecordStoreCreateSelectPrefixWithTableExpressionAndAlias", "CSDBRecordStoreCreateSelectStatement",
	"CSDBRecordStoreCreateTablesForClass", "CSDBRecordStoreCreateWithPath", "CSDBRecordStoreDestroy", "CSDBRecordStoreGetContext",
	"CSDBRecordStoreGetDatabase", "CSDBRecordStoreGetLastSequenceNumber", "CSDBRecordStoreGetRecordIDForRowid",
	"CSDBRecordStoreGetRowidForRecordID", "CSDBRecordStoreGetSequenceNumber", "CSDBRecordStoreHasUnsavedChanges",
	"CSDBRecordStoreInvalidateCaches", "CSDBRecordStoreInvalidateCachesWithStore", "CSDBRecordStoreIsLoggingChanges",
	"CSDBRecordStoreLogBasicChanges", "CSDBRecordStoreLogChanges", "CSDBRecordStoreProcessAddedRecords",
	"CSDBRecordStoreProcessAddedRecordsWithPolicy", "CSDBRecordStoreProcessAddedRecordsWithPolicyAndTransactionType",
	"CSDBRecordStoreProcessDeletedRecordsWithPolicyAndTransactionType", "CSDBRecordStoreProcessQuery",
	"CSDBRecordStoreProcessRecordStatementWithPropertyIndices", "CSDBRecordStoreProcessStatement",
	"CSDBRecordStoreProcessStatementWithPropertyIndices", "CSDBRecordStoreRecordCommitChangesAndRelease",
	"CSDBRecordStoreRecordCommitChangesAndReleaseUnlocked", "CSDBRecordStoreRefFromThreadedRecordStoreRef",
	"CSDBRecordStoreRegisterClass", "CSDBRecordStoreRemoveRecord", "CSDBRecordStoreRemoveRecordOfClassWithUID",
	"CSDBRecordStoreRevert", "CSDBRecordStoreSave", "CSDBRecordStoreSaveAndInvalidateCaches", "CSDBRecordStoreSaveWithCallback",
	"CSDBRecordStoreSaveWithCallbackAndTransactionType", "CSDBRecordStoreSaveWithPreAndPostCallbacksAndTransactionType",
	"CSDBRecordStoreSetContext", "CSDBRecordStoreSetSetupHandler", "CSDBRecordStoreSetValueForProperty", "CSDBRecordUnloadProperty",
	"CSDBRegisterReconnectBlockWithIdentifier", "CSDBSetAsideInPlaceCorruptedDatabaseHandler", "CSDBSetCorruptedDatabaseHandler",
	"CSDBSqliteBackupDatabase", "CSDBSqliteBindBlobFromCFData", "CSDBSqliteBindColumnValue", "CSDBSqliteBindDouble",
	"CSDBSqliteBindInt", "CSDBSqliteBindInt64", "CSDBSqliteBindNull", "CSDBSqliteBindTextFromCFArrayOfCFStrings",
	"CSDBSqliteBindTextFromCFString", "CSDBSqliteConnectionAddRecord", "CSDBSqliteConnectionAddRecordWithRowid",
	"CSDBSqliteConnectionBegin", "CSDBSqliteConnectionBeginTransactionType", "CSDBSqliteConnectionCheckNoConnectionError",
	"CSDBSqliteConnectionCommit", "CSDBSqliteConnectionCopyValueForProperty", "CSDBSqliteConnectionCopyValuesForPropertiesLike",
	"CSDBSqliteConnectionDatabaseVersion", "CSDBSqliteConnectionFlushStatementCache", "CSDBSqliteConnectionGetBusyTimeout",
	"CSDBSqliteConnectionIntegerForProperty", "CSDBSqliteConnectionIntegerForPropertyWithDefaultValue",
	"CSDBSqliteConnectionPerformSQL", "CSDBSqliteConnectionRollback", "CSDBSqliteConnectionRowidOfLastInsert",
	"CSDBSqliteConnectionSetBusyTimeout", "CSDBSqliteConnectionSetIntegerForProperty", "CSDBSqliteConnectionSetValueForProperty",
	"CSDBSqliteConnectionStatementForSQL", "CSDBSqliteConnectionUpdateRecord", "CSDBSqliteDatabaseCheckIntegrity",
	"CSDBSqliteDatabaseCheckpointAndVacuum", "CSDBSqliteDatabaseClose", "CSDBSqliteDatabaseCloseAllConnections",
	"CSDBSqliteDatabaseConnectionForReading", "CSDBSqliteDatabaseConnectionForWriting",
	"CSDBSqliteDatabaseConnectionForWritingWithOwnership", "CSDBSqliteDatabaseCopyValueForProperty",
	"CSDBSqliteDatabaseCreateWithPath", "CSDBSqliteDatabaseDefaultSetupHandler", "CSDBSqliteDatabaseFromThreadedRecordStoreRef",
	"CSDBSqliteDatabasePath", "CSDBSqliteDatabaseRegisterFunctionForDB", "CSDBSqliteDatabaseReleaseSqliteConnection",
	"CSDBSqliteDatabaseReleaseSqliteStatement", "CSDBSqliteDatabaseSetConnectionInitializer",
	"CSDBSqliteDatabaseSetDataProtectionClass", "CSDBSqliteDatabaseSetLoggingEnabled", "CSDBSqliteDatabaseSetLookAsideConfig",
	"CSDBSqliteDatabaseSetMigrationHandlers", "CSDBSqliteDatabaseSetSetupHandler",
	"CSDBSqliteDatabaseSetShouldMigrateInExternalProcess", "CSDBSqliteDatabaseSetValueForProperty", "CSDBSqliteDatabaseSetVersion",
	"CSDBSqliteDatabaseStatementForReading", "CSDBSqliteDatabaseStatementForWriting", "CSDBSqliteDatabaseVacuum",
	"CSDBSqliteDeleteDatabase", "CSDBSqliteErrMsg", "CSDBSqlitePreparedStatement", "CSDBSqliteSetDefaultPageCacheSize",
	"CSDBSqliteSetupLoggingForDatabaseHandle", "CSDBSqliteStatementApplyValuesFromRecord",
	"CSDBSqliteStatementApplyValuesFromRecordWithNullValue", "CSDBSqliteStatementBindValuesForColumns",
	"CSDBSqliteStatementCopyAllRowsStringsForColumnsAtIndices", "CSDBSqliteStatementCopyDataResult",
	"CSDBSqliteStatementCopyStringResult", "CSDBSqliteStatementCopyStringsForColumnsAtIndices", "CSDBSqliteStatementInteger64Result",
	"CSDBSqliteStatementInteger64ResultColumn", "CSDBSqliteStatementIntegerResult", "CSDBSqliteStatementPerform",
	"CSDBSqliteStatementReset", "CSDBSqliteStatementSendResults", "CSDBSqliteStep", "CSDBSqliteStepWithConnection",
	"CSDBSqliteUtilitiesGetSchemaVersionAtPath", "CSDBSqliteUtilitiesGetSchemaVersionAtPathWithProtection",
	"CSDBThreadedRecordStoreEnsureDatabaseSetup", "CSDBThreadedRecordStoreEnsureDatabaseSetupWithProtection",
	"CSDBThreadedRecordStoreGetQueue", "CSDBThreadedRecordStoreGetSequenceNumber", "CSDBThreadedRecordStoreOwnsCurrentThread",
	"CSDBThreadedRecordStoreRegisterClass", "CSDBThreadedRecordStoreTeardownDatabase",
};
_Static_assert(sizeof(kStrings) / sizeof(kStrings[0]) == 2, "expected 2 strings");
_Static_assert(sizeof(kMethodTables) / sizeof(kMethodTables[0]) == 3, "expected 3 method tables");
_Static_assert(sizeof(kStubFuncs) / sizeof(kStubFuncs[0]) == 208, "expected 208 stubs");

static int has_suffix(const char *s, const char *suffix)
{
	size_t slen = strlen(s), suflen = strlen(suffix);
	return slen >= suflen && strcmp(s + slen - suflen, suffix) == 0;
}

static int check_macho_header(const void *base)
{
	uint32_t magic = 0, ncmds = 0, sizeofcmds = 0;
	size_t hdr_size = 0;
	memcpy(&magic, base, sizeof(magic));
	if (magic == MH_MAGIC_64) {
		struct mach_header_64 mh;
		memcpy(&mh, base, sizeof(mh));
		ncmds = mh.ncmds; sizeofcmds = mh.sizeofcmds; hdr_size = sizeof(mh);
	} else if (magic == MH_MAGIC) {
		struct mach_header mh;
		memcpy(&mh, base, sizeof(mh));
		ncmds = mh.ncmds; sizeofcmds = mh.sizeofcmds; hdr_size = sizeof(mh);
	} else {
		fprintf(stderr, "FAIL: unexpected Mach-O magic 0x%x\n", magic);
		return 1;
	}
	const uint8_t *cmds = (const uint8_t *)base + hdr_size;
	uint32_t off = 0, walked = 0, id_cnt = 0, dysym_cnt = 0, load_cnt = 0;
	int saw_libsystem = 0, saw_cf = 0, saw_sig = 0, failures = 0;
	for (uint32_t i = 0; i < ncmds; i++) {
		if (sizeofcmds - off < sizeof(struct load_command)) {
			fprintf(stderr, "FAIL: load command header overflows sizeofcmds\n");
			return 1;
		}
		struct load_command lc;
		memcpy(&lc, cmds + off, sizeof(lc));
		if (lc.cmdsize < sizeof(struct load_command) || lc.cmdsize > sizeofcmds - off) {
			fprintf(stderr, "FAIL: invalid load command size %u at off %u\n", lc.cmdsize, off);
			return 1;
		}
		if (lc.cmd == LC_ID_DYLIB || lc.cmd == LC_LOAD_DYLIB) {
			if (lc.cmdsize < sizeof(struct dylib_command)) { fprintf(stderr, "FAIL: short dylib_command\n"); return 1; }
			struct dylib_command dc;
			memcpy(&dc, cmds + off, sizeof(dc));
			uint32_t noff = dc.dylib.name.offset;
			if (noff >= lc.cmdsize || strnlen((const char *)(cmds + off + noff), lc.cmdsize - noff) == lc.cmdsize - noff) {
				fprintf(stderr, "FAIL: unterminated dylib name\n");
				return 1;
			}
			const char *name = (const char *)(cmds + off + noff);
			if (lc.cmd == LC_ID_DYLIB) {
				id_cnt++;
				if (dc.dylib.compatibility_version != (1U << 16)) { fprintf(stderr, "FAIL: compat version 0x%x\n", dc.dylib.compatibility_version); failures++; }
				if (dc.dylib.current_version != (800U << 16)) { fprintf(stderr, "FAIL: current version 0x%x\n", dc.dylib.current_version); failures++; }
				if (!has_suffix(name, kIdSuffix)) { fprintf(stderr, "FAIL: install name %s\n", name); failures++; }
			} else {
				load_cnt++;
				if (strcmp(name, kLibSystemPath) == 0) saw_libsystem++;
				else if (strcmp(name, kCFPaths[0]) == 0 || strcmp(name, kCFPaths[1]) == 0) saw_cf++;
				else { fprintf(stderr, "FAIL: unexpected LC_LOAD_DYLIB %s\n", name); failures++; }
			}
		} else if (lc.cmd == LC_DYSYMTAB) {
			if (lc.cmdsize < sizeof(struct dysymtab_command)) { fprintf(stderr, "FAIL: short LC_DYSYMTAB\n"); return 1; }
			struct dysymtab_command ds;
			memcpy(&ds, cmds + off, sizeof(ds));
			dysym_cnt++;
			if (ds.nextdefsym != 213) { fprintf(stderr, "FAIL: nextdefsym=%u (expected 213)\n", ds.nextdefsym); failures++; }
		} else if (lc.cmd == LC_CODE_SIGNATURE) {
			if (lc.cmdsize < sizeof(struct linkedit_data_command)) { fprintf(stderr, "FAIL: short LC_CODE_SIGNATURE\n"); return 1; }
			saw_sig = 1;
		} else if (lc.cmd == LC_LOAD_WEAK_DYLIB || lc.cmd == LC_REEXPORT_DYLIB ||
		           lc.cmd == LC_LOAD_UPWARD_DYLIB || lc.cmd == LC_LAZY_LOAD_DYLIB) {
			fprintf(stderr, "FAIL: forbidden dylib load command 0x%x\n", lc.cmd);
			failures++;
		}
		off += lc.cmdsize;
		walked++;
	}
	if (walked != ncmds || off > sizeofcmds) { fprintf(stderr, "FAIL: load command walk %u/%u off=%u/%u\n", walked, ncmds, off, sizeofcmds); failures++; }
	if (id_cnt != 1) { fprintf(stderr, "FAIL: LC_ID_DYLIB count %u\n", id_cnt); failures++; }
	if (dysym_cnt != 1) { fprintf(stderr, "FAIL: LC_DYSYMTAB count %u\n", dysym_cnt); failures++; }
	if (load_cnt != 2 || saw_libsystem != 1 || saw_cf != 1) { fprintf(stderr, "FAIL: LC_LOAD_DYLIB count=%u sys=%d cf=%d\n", load_cnt, saw_libsystem, saw_cf); failures++; }
	if (!saw_sig) { fprintf(stderr, "FAIL: missing LC_CODE_SIGNATURE\n"); failures++; }
	return failures;
}

static int dup2_eintr(int oldfd, int newfd)
{
	int rc;
	do { rc = dup2(oldfd, newfd); } while (rc < 0 && errno == EINTR);
	return rc;
}

static int check_stderr_and_errno(void *(*fn)(void), const char *name)
{
	int failures = 0, fds[2];
	int saved_fd = dup(STDERR_FILENO);
	if (saved_fd < 0) { fprintf(stderr, "FAIL: dup(stderr): %s\n", strerror(errno)); return 1; }
	if (pipe(fds) != 0) { fprintf(stderr, "FAIL: pipe: %s\n", strerror(errno)); close(saved_fd); return 1; }
	if (dup2_eintr(fds[1], STDERR_FILENO) < 0) {
		int err = errno; close(fds[0]); close(fds[1]); close(saved_fd);
		fprintf(stderr, "FAIL: dup2(pipe, stderr): %s\n", strerror(err));
		return 1;
	}
	close(fds[1]);
	void *ret = fn();
	int restore_rc = dup2_eintr(saved_fd, STDERR_FILENO);
	clearerr(stderr);
	if (restore_rc < 0) {
		close(STDERR_FILENO);
		failures++;
	}
	char buf[512];
	size_t total = 0;
	while (total < sizeof(buf) - 1) {
		ssize_t n = read(fds[0], buf + total, sizeof(buf) - 1 - total);
		if (n > 0) { total += (size_t)n; continue; }
		if (n < 0 && errno == EINTR) continue;
		if (n < 0) { fprintf(stderr, "FAIL: read(stderr pipe): %s\n", strerror(errno)); failures++; }
		break;
	}
	close(fds[0]);
	buf[total] = '\0';
	if (restore_rc < 0) fprintf(stderr, "FAIL: restore stderr failed\n");
	if (ret != NULL) { fprintf(stderr, "FAIL: %s() != NULL\n", name); failures++; }
	if (strstr(buf, name) == NULL) { fprintf(stderr, "FAIL: stderr capture missing %s (got %zu bytes)\n", name, total); failures++; }

	int sentinels[2] = { EILSEQ, 0 };
	for (size_t i = 0; i < 2; i++) {
		if (close(STDERR_FILENO) != 0) {
			int err = errno; (void)dup2_eintr(saved_fd, STDERR_FILENO); clearerr(stderr);
			fprintf(stderr, "FAIL: close(stderr): %s\n", strerror(err));
			failures++; continue;
		}
		errno = sentinels[i];
		ret = fn();
		int got_errno = errno;
		if (dup2_eintr(saved_fd, STDERR_FILENO) < 0) failures++;
		clearerr(stderr);
		if (ret != NULL) { fprintf(stderr, "FAIL: closed-stderr %s() != NULL\n", name); failures++; }
		if (got_errno != sentinels[i]) { fprintf(stderr, "FAIL: errno clobbered (%d -> %d)\n", sentinels[i], got_errno); failures++; }
	}
	close(saved_fd);
	return failures;
}

static void *lookup_sym(void *handle, const char *name, int *failures)
{
	(void)dlerror();
	void *sym = dlsym(handle, name);
	const char *err = dlerror();
	if (sym == NULL || err != NULL) {
		fprintf(stderr, "FAIL: dlsym(%s): %s\n", name, err != NULL ? err : "NULL");
		(*failures)++;
	}
	return sym;
}

int main(int argc, char **argv)
{
	const char *path = (argc > 1 && argv[1][0] != '\0') ? argv[1] : kDefaultPath;
	int failures = 0;
	(void)dlerror();
	void *handle = dlopen(path, RTLD_NOW | RTLD_LOCAL);
	if (handle == NULL) {
		const char *err = dlerror();
		fprintf(stderr, "FAIL: dlopen(%s): %s\n", path, err != NULL ? err : "unknown error");
		return 1;
	}

	void *probe_sym = lookup_sym(handle, kStubFuncs[0], &failures);
	if (probe_sym != NULL) {
		Dl_info info;
		if (dladdr(probe_sym, &info) == 0 || info.dli_fname == NULL || info.dli_fbase == NULL) {
			fprintf(stderr, "FAIL: dladdr(%s) failed\n", kStubFuncs[0]);
			failures++;
		} else {
			if (!has_suffix(info.dli_fname, "/CoreSDB")) { fprintf(stderr, "FAIL: dladdr dli_fname=%s\n", info.dli_fname); failures++; }
			failures += check_macho_header(info.dli_fbase);
		}
		void *(*probe_fn)(void);
		memcpy(&probe_fn, &probe_sym, sizeof(probe_fn));
		failures += check_stderr_and_errno(probe_fn, kStubFuncs[0]);
	}

	for (size_t i = 0; i < sizeof(kStrings) / sizeof(kStrings[0]); i++) {
		void *sym = lookup_sym(handle, kStrings[i].sym, &failures);
		if (sym == NULL) continue;
		const CFStringRef *ptr = (const CFStringRef *)sym;
		if (*ptr == NULL || CFGetTypeID(*ptr) != CFStringGetTypeID()) {
			fprintf(stderr, "FAIL: %s is not a valid CFStringRef\n", kStrings[i].sym);
			failures++; continue;
		}
		CFStringRef exp = CFStringCreateWithCString(NULL, kStrings[i].value, kCFStringEncodingUTF8);
		char utf8[64];
		if (exp == NULL) { fprintf(stderr, "FAIL: CFStringCreateWithCString(%s)\n", kStrings[i].sym); failures++; continue; }
		if (!CFEqual(*ptr, exp) || CFStringCompare(*ptr, exp, 0) != kCFCompareEqualTo ||
		    CFStringGetLength(*ptr) != (CFIndex)strlen(kStrings[i].value) ||
		    !CFStringGetCString(*ptr, utf8, sizeof(utf8), kCFStringEncodingUTF8) ||
		    strcmp(utf8, kStrings[i].value) != 0) {
			fprintf(stderr, "FAIL: %s value mismatch (expected %s)\n", kStrings[i].sym, kStrings[i].value);
			failures++;
		}
		CFRelease(exp);
	}

	for (size_t i = 0; i < sizeof(kMethodTables) / sizeof(kMethodTables[0]); i++)
		(void)lookup_sym(handle, kMethodTables[i], &failures);

	void *stub_syms[sizeof(kStubFuncs) / sizeof(kStubFuncs[0])];
	for (size_t i = 0; i < sizeof(kStubFuncs) / sizeof(kStubFuncs[0]); i++)
		stub_syms[i] = lookup_sym(handle, kStubFuncs[i], &failures);
	int saved_err = dup(STDERR_FILENO);
	if (saved_err < 0) { fprintf(stderr, "FAIL: dup(stderr) for stub sweep: %s\n", strerror(errno)); failures++; }
	else if (close(STDERR_FILENO) != 0) {
		int err = errno; close(saved_err); saved_err = -1;
		fprintf(stderr, "FAIL: close(stderr) for stub sweep: %s\n", strerror(err)); failures++;
	}
	int bad_stub[sizeof(kStubFuncs) / sizeof(kStubFuncs[0])] = { 0 };
	for (size_t i = 0; i < sizeof(kStubFuncs) / sizeof(kStubFuncs[0]); i++) {
		if (stub_syms[i] == NULL) continue;
		void *(*fn)(void);
		memcpy(&fn, &stub_syms[i], sizeof(fn));
		if (fn() != NULL) bad_stub[i] = 1;
	}
	if (saved_err >= 0) { if (dup2_eintr(saved_err, STDERR_FILENO) < 0) failures++; close(saved_err); clearerr(stderr); }
	for (size_t i = 0; i < sizeof(kStubFuncs) / sizeof(kStubFuncs[0]); i++)
		if (bad_stub[i]) { fprintf(stderr, "FAIL: %s() != NULL\n", kStubFuncs[i]); failures++; }

	(void)dlerror();
	if (dlclose(handle) != 0) {
		const char *err = dlerror();
		fprintf(stderr, "FAIL: dlclose: %s\n", err != NULL ? err : "unknown error");
		failures++;
	}
	if (failures != 0) { fprintf(stderr, "FAIL: coresdb_test (%d failures)\n", failures); return 1; }
	printf("PASS: coresdb_test\n");
	return 0;
}
