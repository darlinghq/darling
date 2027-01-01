/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef CORESDB_H
#define CORESDB_H

#include <CoreFoundation/CoreFoundation.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef CORESDB_EXPORT
#define CORESDB_EXPORT __attribute__((visibility("default")))
#define CORESDB_EXPORT_LOCAL
#endif

/* Exact CFStringRef constants observed in Darling guest probe 06b (Rung 4). */
CORESDB_EXPORT extern const CFStringRef kCSDBRecordErrorDomain;
CORESDB_EXPORT extern const CFStringRef kCSDBRecordSQLiteErrorDomain;

/* Unknown layout, size, alignment, and callbacks (GUESS: zero-initialized placeholder). */
struct CSDBMethodTablePlaceholder {
	unsigned long long reserved[8];
};

CORESDB_EXPORT extern const struct CSDBMethodTablePlaceholder CSDBDataMethods;
CORESDB_EXPORT extern const struct CSDBMethodTablePlaceholder CSDBIntegerMethods;
CORESDB_EXPORT extern const struct CSDBMethodTablePlaceholder CSDBStringMethods;

/* All 208 C function signatures/semantics are unknown; GUESS stubs return NULL (0). */
CORESDB_EXPORT void *CSDBCheckResultWithStatement(void);
CORESDB_EXPORT void *CSDBCreateDirectoriesToPath(void);
CORESDB_EXPORT void *CSDBCreateDirectoriesToPathWithOwnership(void);
CORESDB_EXPORT void *CSDBCreateThreadedRecordStore(void);
CORESDB_EXPORT void *CSDBCreateThreadedRecordStoreWithQOSClass(void);
CORESDB_EXPORT void *CSDBCreateThreadedRecordStoreWithQOSClassAndLookAsideBufferConfig(void);
CORESDB_EXPORT void *CSDBCreateUTF8StringFromCFString(void);
CORESDB_EXPORT void *CSDBDatabasePassesIntegrityCheckAtPath(void);
CORESDB_EXPORT void *CSDBDefaultCorruptedDatabaseHandler(void);
CORESDB_EXPORT void *CSDBDeregisterReconnectBlockWithIdentifier(void);
CORESDB_EXPORT void *CSDBGenerateInClauseForCount(void);
CORESDB_EXPORT void *CSDBGetCorruptDatabaseHandler(void);
CORESDB_EXPORT void *CSDBGetLastSQLCommands(void);
CORESDB_EXPORT void *CSDBGetMobileUserDirectory(void);
CORESDB_EXPORT void *CSDBGetMobileUserGID(void);
CORESDB_EXPORT void *CSDBGetMobileUserUID(void);
CORESDB_EXPORT void *CSDBLogLastCommandsForError(void);
CORESDB_EXPORT void *CSDBPerformBlock(void);
CORESDB_EXPORT void *CSDBPerformBlockAfterDelay(void);
CORESDB_EXPORT void *CSDBPerformLocked(void);
CORESDB_EXPORT void *CSDBPerformLockedSectionForConnectionForReading(void);
CORESDB_EXPORT void *CSDBPerformLockedSectionForConnectionForWriting(void);
CORESDB_EXPORT void *CSDBPerformLockedSectionForDatabase(void);
CORESDB_EXPORT void *CSDBPerformLockedSectionForQueryForReading(void);
CORESDB_EXPORT void *CSDBPerformLockedSectionForQueryForWriting(void);
CORESDB_EXPORT void *CSDBPerformLockedSectionForRecordStore(void);
CORESDB_EXPORT void *CSDBPerformLockedSectionForRecordStoreWithoutInitialize(void);
CORESDB_EXPORT void *CSDBPerformLockedSectionUsingSpinLock(void);
CORESDB_EXPORT void *CSDBPerformLockedSectionUsingUnfairLock(void);
CORESDB_EXPORT void *CSDBPerformUnlocked(void);
CORESDB_EXPORT void *CSDBPerformUnlockedSectionForConnectionForReading(void);
CORESDB_EXPORT void *CSDBPerformUnlockedSectionForConnectionForWriting(void);
CORESDB_EXPORT void *CSDBPerformUnlockedSectionForDatabase(void);
CORESDB_EXPORT void *CSDBPerformUnlockedSectionForQueryForReading(void);
CORESDB_EXPORT void *CSDBPerformUnlockedSectionForQueryForWriting(void);
CORESDB_EXPORT void *CSDBPerformUnlockedSectionForRecordStore(void);
CORESDB_EXPORT void *CSDBPushLastSQLCommand(void);
CORESDB_EXPORT void *CSDBRecordCopyChangedProperties(void);
CORESDB_EXPORT void *CSDBRecordCopyProperty(void);
CORESDB_EXPORT void *CSDBRecordCreate(void);
CORESDB_EXPORT void *CSDBRecordCreateCopy(void);
CORESDB_EXPORT void *CSDBRecordDestroy(void);
CORESDB_EXPORT void *CSDBRecordGetClass(void);
CORESDB_EXPORT void *CSDBRecordGetID(void);
CORESDB_EXPORT void *CSDBRecordGetProperty(void);
CORESDB_EXPORT void *CSDBRecordGetPropertyDescriptor(void);
CORESDB_EXPORT void *CSDBRecordGetSequenceNumber(void);
CORESDB_EXPORT void *CSDBRecordGetStore(void);
CORESDB_EXPORT void *CSDBRecordGetTypeID(void);
CORESDB_EXPORT void *CSDBRecordIndexOfPropertyNamed(void);
CORESDB_EXPORT void *CSDBRecordInitializeProperty(void);
CORESDB_EXPORT void *CSDBRecordInvalidateRecord(void);
CORESDB_EXPORT void *CSDBRecordIsFull(void);
CORESDB_EXPORT void *CSDBRecordIsPendingAdd(void);
CORESDB_EXPORT void *CSDBRecordIsPendingChange(void);
CORESDB_EXPORT void *CSDBRecordIsPendingDelete(void);
CORESDB_EXPORT void *CSDBRecordMarkChanged(void);
CORESDB_EXPORT void *CSDBRecordMarkPropertyChanged(void);
CORESDB_EXPORT void *CSDBRecordSaveStore(void);
CORESDB_EXPORT void *CSDBRecordSetProperty(void);
CORESDB_EXPORT void *CSDBRecordShow(void);
CORESDB_EXPORT void *CSDBRecordStoreAddExistingRecord(void);
CORESDB_EXPORT void *CSDBRecordStoreAddRecord(void);
CORESDB_EXPORT void *CSDBRecordStoreCopyAddedRecords(void);
CORESDB_EXPORT void *CSDBRecordStoreCopyChangedRecords(void);
CORESDB_EXPORT void *CSDBRecordStoreCopyDeletedRecordIDsOfClass(void);
CORESDB_EXPORT void *CSDBRecordStoreCopyInstanceOfClassWithUID(void);
CORESDB_EXPORT void *CSDBRecordStoreCopyValueForProperty(void);
CORESDB_EXPORT void *CSDBRecordStoreCreateColumnList(void);
CORESDB_EXPORT void *CSDBRecordStoreCreateColumnListFromRecordDescriptor(void);
CORESDB_EXPORT void *CSDBRecordStoreCreateColumnListWithAliasAndExtraColumns(void);
CORESDB_EXPORT void *CSDBRecordStoreCreateDistinctColumnList(void);
CORESDB_EXPORT void *CSDBRecordStoreCreateJoinableSelectPrefixFromRecordDescriptor(void);
CORESDB_EXPORT void *CSDBRecordStoreCreateReadColumns(void);
CORESDB_EXPORT void *CSDBRecordStoreCreateSelectPrefix(void);
CORESDB_EXPORT void *CSDBRecordStoreCreateSelectPrefixFromRecordDescriptor(void);
CORESDB_EXPORT void *CSDBRecordStoreCreateSelectPrefixFromRecordDescriptorWithAdditionalColumn(void);
CORESDB_EXPORT void *CSDBRecordStoreCreateSelectPrefixFromRecordDescriptorWithAdditionalColumns(void);
CORESDB_EXPORT void *CSDBRecordStoreCreateSelectPrefixWithTableExpressionAndAlias(void);
CORESDB_EXPORT void *CSDBRecordStoreCreateSelectStatement(void);
CORESDB_EXPORT void *CSDBRecordStoreCreateTablesForClass(void);
CORESDB_EXPORT void *CSDBRecordStoreCreateWithPath(void);
CORESDB_EXPORT void *CSDBRecordStoreDestroy(void);
CORESDB_EXPORT void *CSDBRecordStoreGetContext(void);
CORESDB_EXPORT void *CSDBRecordStoreGetDatabase(void);
CORESDB_EXPORT void *CSDBRecordStoreGetLastSequenceNumber(void);
CORESDB_EXPORT void *CSDBRecordStoreGetRecordIDForRowid(void);
CORESDB_EXPORT void *CSDBRecordStoreGetRowidForRecordID(void);
CORESDB_EXPORT void *CSDBRecordStoreGetSequenceNumber(void);
CORESDB_EXPORT void *CSDBRecordStoreHasUnsavedChanges(void);
CORESDB_EXPORT void *CSDBRecordStoreInvalidateCaches(void);
CORESDB_EXPORT void *CSDBRecordStoreInvalidateCachesWithStore(void);
CORESDB_EXPORT void *CSDBRecordStoreIsLoggingChanges(void);
CORESDB_EXPORT void *CSDBRecordStoreLogBasicChanges(void);
CORESDB_EXPORT void *CSDBRecordStoreLogChanges(void);
CORESDB_EXPORT void *CSDBRecordStoreProcessAddedRecords(void);
CORESDB_EXPORT void *CSDBRecordStoreProcessAddedRecordsWithPolicy(void);
CORESDB_EXPORT void *CSDBRecordStoreProcessAddedRecordsWithPolicyAndTransactionType(void);
CORESDB_EXPORT void *CSDBRecordStoreProcessDeletedRecordsWithPolicyAndTransactionType(void);
CORESDB_EXPORT void *CSDBRecordStoreProcessQuery(void);
CORESDB_EXPORT void *CSDBRecordStoreProcessRecordStatementWithPropertyIndices(void);
CORESDB_EXPORT void *CSDBRecordStoreProcessStatement(void);
CORESDB_EXPORT void *CSDBRecordStoreProcessStatementWithPropertyIndices(void);
CORESDB_EXPORT void *CSDBRecordStoreRecordCommitChangesAndRelease(void);
CORESDB_EXPORT void *CSDBRecordStoreRecordCommitChangesAndReleaseUnlocked(void);
CORESDB_EXPORT void *CSDBRecordStoreRefFromThreadedRecordStoreRef(void);
CORESDB_EXPORT void *CSDBRecordStoreRegisterClass(void);
CORESDB_EXPORT void *CSDBRecordStoreRemoveRecord(void);
CORESDB_EXPORT void *CSDBRecordStoreRemoveRecordOfClassWithUID(void);
CORESDB_EXPORT void *CSDBRecordStoreRevert(void);
CORESDB_EXPORT void *CSDBRecordStoreSave(void);
CORESDB_EXPORT void *CSDBRecordStoreSaveAndInvalidateCaches(void);
CORESDB_EXPORT void *CSDBRecordStoreSaveWithCallback(void);
CORESDB_EXPORT void *CSDBRecordStoreSaveWithCallbackAndTransactionType(void);
CORESDB_EXPORT void *CSDBRecordStoreSaveWithPreAndPostCallbacksAndTransactionType(void);
CORESDB_EXPORT void *CSDBRecordStoreSetContext(void);
CORESDB_EXPORT void *CSDBRecordStoreSetSetupHandler(void);
CORESDB_EXPORT void *CSDBRecordStoreSetValueForProperty(void);
CORESDB_EXPORT void *CSDBRecordUnloadProperty(void);
CORESDB_EXPORT void *CSDBRegisterReconnectBlockWithIdentifier(void);
CORESDB_EXPORT void *CSDBSetAsideInPlaceCorruptedDatabaseHandler(void);
CORESDB_EXPORT void *CSDBSetCorruptedDatabaseHandler(void);
CORESDB_EXPORT void *CSDBSqliteBackupDatabase(void);
CORESDB_EXPORT void *CSDBSqliteBindBlobFromCFData(void);
CORESDB_EXPORT void *CSDBSqliteBindColumnValue(void);
CORESDB_EXPORT void *CSDBSqliteBindDouble(void);
CORESDB_EXPORT void *CSDBSqliteBindInt(void);
CORESDB_EXPORT void *CSDBSqliteBindInt64(void);
CORESDB_EXPORT void *CSDBSqliteBindNull(void);
CORESDB_EXPORT void *CSDBSqliteBindTextFromCFArrayOfCFStrings(void);
CORESDB_EXPORT void *CSDBSqliteBindTextFromCFString(void);
CORESDB_EXPORT void *CSDBSqliteConnectionAddRecord(void);
CORESDB_EXPORT void *CSDBSqliteConnectionAddRecordWithRowid(void);
CORESDB_EXPORT void *CSDBSqliteConnectionBegin(void);
CORESDB_EXPORT void *CSDBSqliteConnectionBeginTransactionType(void);
CORESDB_EXPORT void *CSDBSqliteConnectionCheckNoConnectionError(void);
CORESDB_EXPORT void *CSDBSqliteConnectionCommit(void);
CORESDB_EXPORT void *CSDBSqliteConnectionCopyValueForProperty(void);
CORESDB_EXPORT void *CSDBSqliteConnectionCopyValuesForPropertiesLike(void);
CORESDB_EXPORT void *CSDBSqliteConnectionDatabaseVersion(void);
CORESDB_EXPORT void *CSDBSqliteConnectionFlushStatementCache(void);
CORESDB_EXPORT void *CSDBSqliteConnectionGetBusyTimeout(void);
CORESDB_EXPORT void *CSDBSqliteConnectionIntegerForProperty(void);
CORESDB_EXPORT void *CSDBSqliteConnectionIntegerForPropertyWithDefaultValue(void);
CORESDB_EXPORT void *CSDBSqliteConnectionPerformSQL(void);
CORESDB_EXPORT void *CSDBSqliteConnectionRollback(void);
CORESDB_EXPORT void *CSDBSqliteConnectionRowidOfLastInsert(void);
CORESDB_EXPORT void *CSDBSqliteConnectionSetBusyTimeout(void);
CORESDB_EXPORT void *CSDBSqliteConnectionSetIntegerForProperty(void);
CORESDB_EXPORT void *CSDBSqliteConnectionSetValueForProperty(void);
CORESDB_EXPORT void *CSDBSqliteConnectionStatementForSQL(void);
CORESDB_EXPORT void *CSDBSqliteConnectionUpdateRecord(void);
CORESDB_EXPORT void *CSDBSqliteDatabaseCheckIntegrity(void);
CORESDB_EXPORT void *CSDBSqliteDatabaseCheckpointAndVacuum(void);
CORESDB_EXPORT void *CSDBSqliteDatabaseClose(void);
CORESDB_EXPORT void *CSDBSqliteDatabaseCloseAllConnections(void);
CORESDB_EXPORT void *CSDBSqliteDatabaseConnectionForReading(void);
CORESDB_EXPORT void *CSDBSqliteDatabaseConnectionForWriting(void);
CORESDB_EXPORT void *CSDBSqliteDatabaseConnectionForWritingWithOwnership(void);
CORESDB_EXPORT void *CSDBSqliteDatabaseCopyValueForProperty(void);
CORESDB_EXPORT void *CSDBSqliteDatabaseCreateWithPath(void);
CORESDB_EXPORT void *CSDBSqliteDatabaseDefaultSetupHandler(void);
CORESDB_EXPORT void *CSDBSqliteDatabaseFromThreadedRecordStoreRef(void);
CORESDB_EXPORT void *CSDBSqliteDatabasePath(void);
CORESDB_EXPORT void *CSDBSqliteDatabaseRegisterFunctionForDB(void);
CORESDB_EXPORT void *CSDBSqliteDatabaseReleaseSqliteConnection(void);
CORESDB_EXPORT void *CSDBSqliteDatabaseReleaseSqliteStatement(void);
CORESDB_EXPORT void *CSDBSqliteDatabaseSetConnectionInitializer(void);
CORESDB_EXPORT void *CSDBSqliteDatabaseSetDataProtectionClass(void);
CORESDB_EXPORT void *CSDBSqliteDatabaseSetLoggingEnabled(void);
CORESDB_EXPORT void *CSDBSqliteDatabaseSetLookAsideConfig(void);
CORESDB_EXPORT void *CSDBSqliteDatabaseSetMigrationHandlers(void);
CORESDB_EXPORT void *CSDBSqliteDatabaseSetSetupHandler(void);
CORESDB_EXPORT void *CSDBSqliteDatabaseSetShouldMigrateInExternalProcess(void);
CORESDB_EXPORT void *CSDBSqliteDatabaseSetValueForProperty(void);
CORESDB_EXPORT void *CSDBSqliteDatabaseSetVersion(void);
CORESDB_EXPORT void *CSDBSqliteDatabaseStatementForReading(void);
CORESDB_EXPORT void *CSDBSqliteDatabaseStatementForWriting(void);
CORESDB_EXPORT void *CSDBSqliteDatabaseVacuum(void);
CORESDB_EXPORT void *CSDBSqliteDeleteDatabase(void);
CORESDB_EXPORT void *CSDBSqliteErrMsg(void);
CORESDB_EXPORT void *CSDBSqlitePreparedStatement(void);
CORESDB_EXPORT void *CSDBSqliteSetDefaultPageCacheSize(void);
CORESDB_EXPORT void *CSDBSqliteSetupLoggingForDatabaseHandle(void);
CORESDB_EXPORT void *CSDBSqliteStatementApplyValuesFromRecord(void);
CORESDB_EXPORT void *CSDBSqliteStatementApplyValuesFromRecordWithNullValue(void);
CORESDB_EXPORT void *CSDBSqliteStatementBindValuesForColumns(void);
CORESDB_EXPORT void *CSDBSqliteStatementCopyAllRowsStringsForColumnsAtIndices(void);
CORESDB_EXPORT void *CSDBSqliteStatementCopyDataResult(void);
CORESDB_EXPORT void *CSDBSqliteStatementCopyStringResult(void);
CORESDB_EXPORT void *CSDBSqliteStatementCopyStringsForColumnsAtIndices(void);
CORESDB_EXPORT void *CSDBSqliteStatementInteger64Result(void);
CORESDB_EXPORT void *CSDBSqliteStatementInteger64ResultColumn(void);
CORESDB_EXPORT void *CSDBSqliteStatementIntegerResult(void);
CORESDB_EXPORT void *CSDBSqliteStatementPerform(void);
CORESDB_EXPORT void *CSDBSqliteStatementReset(void);
CORESDB_EXPORT void *CSDBSqliteStatementSendResults(void);
CORESDB_EXPORT void *CSDBSqliteStep(void);
CORESDB_EXPORT void *CSDBSqliteStepWithConnection(void);
CORESDB_EXPORT void *CSDBSqliteUtilitiesGetSchemaVersionAtPath(void);
CORESDB_EXPORT void *CSDBSqliteUtilitiesGetSchemaVersionAtPathWithProtection(void);
CORESDB_EXPORT void *CSDBThreadedRecordStoreEnsureDatabaseSetup(void);
CORESDB_EXPORT void *CSDBThreadedRecordStoreEnsureDatabaseSetupWithProtection(void);
CORESDB_EXPORT void *CSDBThreadedRecordStoreGetQueue(void);
CORESDB_EXPORT void *CSDBThreadedRecordStoreGetSequenceNumber(void);
CORESDB_EXPORT void *CSDBThreadedRecordStoreOwnsCurrentThread(void);
CORESDB_EXPORT void *CSDBThreadedRecordStoreRegisterClass(void);
CORESDB_EXPORT void *CSDBThreadedRecordStoreTeardownDatabase(void);

#ifdef CORESDB_EXPORT_LOCAL
#undef CORESDB_EXPORT
#undef CORESDB_EXPORT_LOCAL
#endif

#ifdef __cplusplus
}
#endif

#endif /* CORESDB_H */
