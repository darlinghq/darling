// CFLAGS: -fobjc-arc -framework Foundation -framework CloudKit
/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

// Key-value coding of a CKRecord reads and writes its fields, and the names of some of its properties can't
// be used for fields. News sets fields this way. Behaviour as on macOS 26.7.3.

#import <CloudKit/CloudKit.h>
#include <stdio.h>

static int failures;
#define CHECK(...) do { BOOL ok = !!(__VA_ARGS__); printf("%s %s\n", ok ? "PASS" : "FAIL", #__VA_ARGS__); failures += !ok; } while (0)

static CKRecord *newRecord(void)
{
    return [[CKRecord alloc] initWithRecordType:@"Type" recordID:[[CKRecordID alloc] initWithRecordName:@"name"]];
}

static NSString *raised(void (^block)(void))
{
    @try {
        block();
    } @catch (NSException *exception) {
        return exception.reason;
    }
    return nil;
}

@interface TitledRecord : CKRecord
#if !__OBJC2__
{
    NSString *_title;
}
#endif
@property (nonatomic, copy) NSString *title;
@end
@implementation TitledRecord
// The i386 runtime does not synthesize properties.
#if !__OBJC2__
- (NSString *)title { return _title; }
- (void)setTitle:(NSString *)title { _title = [title copy]; }
#endif
@end

// Archives an object under another class name, with whatever values a damaged or crafted archive might hold.
@interface Forged : NSObject <NSSecureCoding>
#if !__OBJC2__
{
    NSDictionary *_fields;
}
#endif
@property (nonatomic, copy) NSDictionary *fields;
@end
@implementation Forged
#if !__OBJC2__
- (NSDictionary *)fields { return _fields; }
- (void)setFields:(NSDictionary *)fields { _fields = [fields copy]; }
#endif
+ (BOOL)supportsSecureCoding { return YES; }
- (instancetype)initWithCoder:(NSCoder *)coder { return nil; }
- (void)encodeWithCoder:(NSCoder *)coder
{
    for (NSString *key in self.fields)
        [coder encodeObject:self.fields[key] forKey:key];
}
@end
@interface ForgedID : Forged
@end
@implementation ForgedID
@end

static BOOL decodes(NSDictionary *record, NSDictionary *recordID)
{
    NSMutableDictionary *fields = [record mutableCopy];
    if (recordID != nil) {
        ForgedID *forgedID = [[ForgedID alloc] init];
        forgedID.fields = recordID;
        fields[@"RecordID"] = forgedID;
    }
    Forged *forged = [[Forged alloc] init];
    forged.fields = fields;
    NSKeyedArchiver *archiver = [[NSKeyedArchiver alloc] initRequiringSecureCoding:YES];
    [archiver setClassName:@"CKRecord" forClass:[Forged class]];
    [archiver setClassName:@"CKRecordID" forClass:[ForgedID class]];
    [archiver encodeObject:forged forKey:NSKeyedArchiveRootObjectKey];
    [archiver finishEncoding];
    NSError *error = nil;
    CKRecord *decoded = [NSKeyedUnarchiver unarchivedObjectOfClass:[CKRecord class] fromData:archiver.encodedData error:&error];
    return decoded != nil && error == nil;
}

static void testForgedArchives(void)
{
    CKRecordID *recordID = [[CKRecordID alloc] initWithRecordName:@"name"];
    NSDictionary *good = @{ @"RecordType" : @"Type", @"RecordID" : recordID };
    CHECK(decodes(good, nil));
    CHECK(!decodes(@{ @"RecordType" : @"Type", @"RecordID" : @"name" }, nil));
    CHECK(!decodes(@{ @"RecordType" : @1, @"RecordID" : recordID }, nil));
    CHECK(decodes(good, @{ @"RecordName" : @"name", @"ZoneID" : recordID.zoneID }));
    CHECK(!decodes(good, @{ @"RecordName" : @"name", @"ZoneID" : @"zone" }));
    for (NSString *key in @[ @"RecordChangeTag", @"CreatorUserRecordID", @"CreationDate", @"Parent", @"Share", @"ChangedKeys" ]) {
        NSMutableDictionary *fields = [good mutableCopy];
        fields[key] = @1;
        printf("%s: ", key.UTF8String);
        CHECK(!decodes(fields, nil));
    }
    for (id values in @[ @"values", @{ @"field" : @{} }, @{ @"field" : @[ @{} ] } ]) {
        NSMutableDictionary *fields = [good mutableCopy];
        fields[@"Values"] = values;
        CHECK(!decodes(fields, nil));
    }
}

int main(void)
{
    @autoreleasepool {
        testForgedArchives();
        CKRecord *record = newRecord();
        CHECK(raised(^{ [record setValue:@1 forKey:@"field"]; }) == nil);
        CHECK([record[@"field"] isEqual:@1] && [[record valueForKey:@"field"] isEqual:@1]);
        CHECK([record.changedKeys isEqual:@[ @"field" ]]);
        CHECK(raised(^{ [record setValue:nil forKey:@"field"]; }) == nil && record[@"field"] == nil && record.allKeys.count == 0);
        CHECK(raised(^{ if ([record valueForKey:@"missing"] != nil || [record valueForKey:@"not a key"] != nil) abort(); }) == nil);

        // The rules for fields hold
        CHECK([raised(^{ [record setValue:[NSNull null] forKey:@"field"]; }) isEqual:@"Objects of class NSNull cannot be set on CKRecordValueStore"]);
        CHECK([raised(^{ [record setValue:@1 forKey:@"not a key"]; }) isEqual:@"recordKey (not a key) contains invalid characters"]);

        // The record's own properties: readable, but not as fields
        CHECK([[record valueForKey:@"recordType"] isEqual:@"Type"] && [record[@"recordType"] isEqual:@"Type"]);
        CHECK([[record valueForKeyPath:@"recordID.recordName"] isEqual:@"name"]);
        CHECK([[record valueForKey:@"changedKeys"] isEqual:@[ @"field" ]] && [record valueForKey:@"etag"] == nil);
        for (NSString *key in @[ @"recordType", @"recordID", @"recordChangeTag", @"creationDate", @"modificationDate", @"creatorUserRecordID",
                                 @"lastModifiedUserRecordID", @"changedKeys", @"allTokens", @"etag" ]) {
            printf("%s: ", key.UTF8String);
            NSString *reason = [NSString stringWithFormat:@"\"%@\" is a reserved key name", key];
            CHECK([raised(^{ [newRecord() setValue:@"x" forKey:key]; }) isEqual:reason] && [raised(^{ newRecord()[key] = @"x"; }) isEqual:reason]
                  && [raised(^{ newRecord()[key] = nil; }) isEqual:reason] && [newRecord() objectForKey:key] == nil);
        }

        // Any other name is a field, also when there is a property or method with that name
        for (NSString *key in @[ @"parent", @"share", @"allKeys", @"description", @"zoneID" ]) {
            CKRecord *other = newRecord();
            printf("%s: ", key.UTF8String);
            CHECK([other valueForKey:key] == nil && raised(^{ [other setValue:@"x" forKey:key]; }) == nil && [other[key] isEqual:@"x"]);
        }
        TitledRecord *titled = [[TitledRecord alloc] initWithRecordType:@"Type"];
        CHECK(raised(^{ [titled setValue:@"x" forKey:@"title"]; }) == nil && titled.title == nil && [titled[@"title"] isEqual:@"x"]);
        CKShare *share = [[CKShare alloc] initWithRootRecord:record];
        CHECK(raised(^{ [share setValue:@"x" forKey:CKShareTitleKey]; }) == nil && [[share valueForKey:CKShareTitleKey] isEqual:@"x"]);

        // The bulk methods work on fields too
        CKRecord *bulk = newRecord();
        CHECK(raised(^{ [bulk setValuesForKeysWithDictionary:@{ @"a" : @"x", @"b" : @1 }]; }) == nil && [bulk[@"a"] isEqual:@"x"] && [bulk[@"b"] isEqual:@1]);
        CHECK(raised(^{ [bulk setNilValueForKey:@"b"]; }) == nil && [bulk.allKeys isEqual:@[ @"a" ]] && bulk.changedKeys.count == 2);
        CHECK([[bulk dictionaryWithValuesForKeys:@[ @"a", @"b" ]] isEqual:(@{ @"a" : @"x", @"b" : [NSNull null] })]);
    }
    printf("%d failures\n", failures);
    return failures != 0;
}
