/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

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
#import <AddressBook/ABRecord.h>
#import <CoreData/CoreData.h>
#import <Foundation/Foundation.h>
#import <darling-stub-forwarding.h>
#include <pthread.h>

// Private classes that Contacts links. Darling has no contacts database or account service behind them, so unknown messages
// are logged and answered with nil. Superclasses and protocols as on macOS 26.7.3.
// Test: tests/src/addressbook_contacts_names.m

#define PLACEHOLDER(name) \
@implementation name \
- (NSMethodSignature *)methodSignatureForSelector:(SEL)selector { return [super methodSignatureForSelector: selector] ?: DarlingStubMethodSignature(selector); } \
- (void)forwardInvocation:(NSInvocation *)invocation { DarlingStubForwardInvocation(self, invocation); } \
+ (NSMethodSignature *)methodSignatureForSelector:(SEL)selector { return [super methodSignatureForSelector: selector] ?: DarlingStubMethodSignature(selector); } \
+ (void)forwardInvocation:(NSInvocation *)invocation { DarlingStubForwardInvocation(self, invocation); }

// Nothing is kept: an archive written elsewhere loses its contents here, so reading one is logged.
#define EMPTY_CODING \
+ (BOOL)supportsSecureCoding { return YES; } \
- (instancetype)initWithCoder:(NSCoder *)coder { NSLog(@"Stub called: contents of an archived %@ are ignored", [self class]); return [self init]; } \
- (void)encodeWithCoder:(NSCoder *)coder { }

#define EMPTY_COPYING \
- (id)copyWithZone:(NSZone *)zone { return [[[self class] allocWithZone: zone] init]; }

@interface ABRecord (Storage)
- (NSMutableDictionary *)_propertyStorage:(BOOL)create;
@end

@interface ABGroup : ABRecord <NSCopying>
@end
PLACEHOLDER(ABGroup)

- (id)copyWithZone:(NSZone *)zone
{
    ABGroup *copy = [[[self class] allocWithZone:zone] init];
    @synchronized(self) {
        [[copy _propertyStorage:YES] setDictionary:[self _propertyStorage:YES]];
    }
    return copy;
}

@end

@interface ABSpecialGroup : ABGroup
@end
PLACEHOLDER(ABSpecialGroup)
@end

@interface ABCNFetchRequest : NSObject <NSCopying>
@end
PLACEHOLDER(ABCNFetchRequest)
EMPTY_COPYING
@end

@interface ABACAccount : NSObject <NSSecureCoding>
@end
PLACEHOLDER(ABACAccount)
EMPTY_CODING
@end

@interface ABACAccountStore : NSObject
@end
PLACEHOLDER(ABACAccountStore)
@end

@interface ABAccount : NSObject
@end
PLACEHOLDER(ABAccount)
@end

@interface ABAccountComponents : NSObject
@end
PLACEHOLDER(ABAccountComponents)
@end

@interface ABAccountFactory : NSObject
@end
PLACEHOLDER(ABAccountFactory)
@end

// SPI. GUESS: sharedRepository returns a process-wide singleton; allAccounts and
// enabledAccounts return empty arrays because Darling has no account store.
@interface ABAccountRepository : NSObject
+ (ABAccountRepository *)sharedRepository;
- (NSArray *)allAccounts;
- (NSArray *)enabledAccounts;
@end
static ABAccountRepository *gSharedAccountRepository = nil;
static pthread_once_t gSharedAccountRepositoryOnce = PTHREAD_ONCE_INIT;

static void initSharedAccountRepository(void)
{
    gSharedAccountRepository = [[ABAccountRepository alloc] init];
}

PLACEHOLDER(ABAccountRepository)

+ (ABAccountRepository *)sharedRepository
{
    pthread_once(&gSharedAccountRepositoryOnce, initSharedAccountRepository);
    return gSharedAccountRepository;
}

- (NSArray *)allAccounts
{
    return [NSArray array];
}

- (NSArray *)enabledAccounts
{
    return [NSArray array];
}

@end

@interface ABAccountSearchPolicy : NSObject
@end
PLACEHOLDER(ABAccountSearchPolicy)
@end

@interface ABAccountStatus : NSObject
@end
PLACEHOLDER(ABAccountStatus)
@end

@interface ABAddressBookInitOptions : NSObject
@end
PLACEHOLDER(ABAddressBookInitOptions)
@end

@interface ABAddressBookURLFactory : NSObject
@end
PLACEHOLDER(ABAddressBookURLFactory)
@end

@interface ABAddressKitBridge : NSObject
@end
PLACEHOLDER(ABAddressKitBridge)
@end

@interface ABAllGroup : ABSpecialGroup
@end
PLACEHOLDER(ABAllGroup)
@end

@interface ABBookCommand : NSObject
@end
PLACEHOLDER(ABBookCommand)
@end

@interface ABCN : NSObject
@end
PLACEHOLDER(ABCN)
@end

@interface ABCNAddressFormats : NSObject
@end
PLACEHOLDER(ABCNAddressFormats)
@end

@interface ABCNContact : NSObject <NSCopying, NSMutableCopying, NSSecureCoding>
@end
PLACEHOLDER(ABCNContact)
EMPTY_COPYING
- (id)mutableCopyWithZone:(NSZone *)zone { return [self copyWithZone: zone]; }
EMPTY_CODING
@end

@interface ABCNContactFetchRequest : ABCNFetchRequest
@end
PLACEHOLDER(ABCNContactFetchRequest)
@end

@interface ABCNContactIdentifier : NSObject <NSCopying, NSSecureCoding>
@end
PLACEHOLDER(ABCNContactIdentifier)
- (id)copyWithZone:(NSZone *)zone { return [self retain]; }
EMPTY_CODING
@end

@interface ABCNContactStore : NSObject
@end
PLACEHOLDER(ABCNContactStore)
@end

@interface ABCNLabeledValue : NSObject <NSSecureCoding>
@end
PLACEHOLDER(ABCNLabeledValue)
EMPTY_CODING
@end

@interface ABDefaultAccountPreference : NSObject
@end
PLACEHOLDER(ABDefaultAccountPreference)
@end

@interface ABDSuggestionLogger : NSObject
@end
PLACEHOLDER(ABDSuggestionLogger)
@end

@interface ABFetchesContactsForVCardExport : NSObject
@end
PLACEHOLDER(ABFetchesContactsForVCardExport)
@end

@interface ABGlobalReference : NSObject
@end
PLACEHOLDER(ABGlobalReference)
@end

@interface ABGroupAcceptDropAction : NSObject
@end
PLACEHOLDER(ABGroupAcceptDropAction)
@end

@interface ABManagedObjectContext : NSManagedObjectContext
@end
PLACEHOLDER(ABManagedObjectContext)
@end

@interface ABMetadataOperationController : NSObject
@end
PLACEHOLDER(ABMetadataOperationController)
@end

@interface ABMetadataType : NSObject
@end
PLACEHOLDER(ABMetadataType)
@end

@interface ABNameCollisionMap : NSObject
@end
PLACEHOLDER(ABNameCollisionMap)
@end

@interface ABNamesvCardFiles : NSObject
@end
PLACEHOLDER(ABNamesvCardFiles)
@end

@interface ABPersistentStoreCoordinatorCache : NSObject
@end
PLACEHOLDER(ABPersistentStoreCoordinatorCache)
@end

@interface ABPersonSorting : NSObject
@end
PLACEHOLDER(ABPersonSorting)
@end

@interface ABPersonVCardParsedResultBuilderFactory : NSObject
@end
PLACEHOLDER(ABPersonVCardParsedResultBuilderFactory)
@end

@interface ABPostalAddressFormatter : NSObject
@end
PLACEHOLDER(ABPostalAddressFormatter)
@end

@interface ABReadOnlyPersistenceBackendDecorator : NSObject
@end
PLACEHOLDER(ABReadOnlyPersistenceBackendDecorator)
@end

@interface ABShowAuthorizationPaneUIAction : NSObject
@end
PLACEHOLDER(ABShowAuthorizationPaneUIAction)
@end

@interface ABSmartGroup : ABGroup
@end
PLACEHOLDER(ABSmartGroup)
@end

@interface ABStaticAccountCollection : NSObject
@end
PLACEHOLDER(ABStaticAccountCollection)
@end

@interface ABSummaryOperation : NSOperation
@end
PLACEHOLDER(ABSummaryOperation)
@end

@interface ABSyncManager : NSObject
@end
PLACEHOLDER(ABSyncManager)
@end

@interface ABTracedLog : NSObject
@end
PLACEHOLDER(ABTracedLog)
@end

// SPI. GUESS: makeUndoManager returns a fresh autoreleased ABUndoManager instance.
@interface ABUndoManager : NSUndoManager
+ (instancetype)makeUndoManager;
@end
// No forwarding here: NSUndoManager records undo actions in its own -forwardInvocation:.
@implementation ABUndoManager

+ (instancetype)makeUndoManager
{
    return [[[self alloc] init] autorelease];
}

@end

@interface ABUserDefaults : NSObject
@end
PLACEHOLDER(ABUserDefaults)
@end

@interface ABVCardFileSerializer : NSObject
@end
PLACEHOLDER(ABVCardFileSerializer)
@end

@interface PHXSource : NSObject <NSCopying>
@end
PLACEHOLDER(PHXSource)
EMPTY_COPYING
@end
