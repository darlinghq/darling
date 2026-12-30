/*
 This file is part of Darling.

 Copyright (C) 2017 Lubos Dolezel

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

#ifndef CONTACTS_CNCHANGEHISTORYFETCHREQUEST_H
#define CONTACTS_CNCHANGEHISTORYFETCHREQUEST_H

#import <Contacts/CNContact.h>
#import <Contacts/CNContactStore.h>
#import <Contacts/CNFetchRequest.h>
#import <Contacts/CNGroup.h>
#import <Contacts/CNKeyDescriptor.h>

NS_ASSUME_NONNULL_BEGIN

@interface CNChangeHistoryFetchRequest : CNFetchRequest
@property (nullable, copy, nonatomic) NSData *startingToken;
@property (nullable, copy, nonatomic) NSArray<id<CNKeyDescriptor>> *additionalContactKeyDescriptors;
@property (nonatomic) BOOL shouldUnifyResults;
@property (nonatomic) BOOL mutableObjects;
@property (nonatomic) BOOL includeGroupChanges;
@property (nullable, copy, nonatomic) NSArray<NSString *> *excludedTransactionAuthors;
@end

@protocol CNChangeHistoryEventVisitor;

@interface CNChangeHistoryEvent : NSObject <NSCopying>
- (void)acceptEventVisitor:(id<CNChangeHistoryEventVisitor>)visitor;
@end

@interface CNChangeHistoryDropEverythingEvent : CNChangeHistoryEvent
@end

@interface CNChangeHistoryAddContactEvent : CNChangeHistoryEvent
@property (readonly, strong, nonatomic) CNContact *contact;
@property (nullable, readonly, strong, nonatomic) NSString *containerIdentifier;
@end

@interface CNChangeHistoryAddGroupEvent : CNChangeHistoryEvent
@property (readonly, strong, nonatomic) CNGroup *group;
@property (readonly, strong, nonatomic) NSString *containerIdentifier;
@end

@protocol CNChangeHistoryEventVisitor <NSObject>
- (void)visitDropEverythingEvent:(CNChangeHistoryDropEverythingEvent *)event;
- (void)visitAddContactEvent:(CNChangeHistoryAddContactEvent *)event;
@optional
- (void)visitAddGroupEvent:(CNChangeHistoryAddGroupEvent *)event;
@end

@interface CNFetchResult<ValueType> : NSObject
@property (nonatomic, readonly, strong) ValueType value;
@property (nonatomic, readonly, copy) NSData *currentHistoryToken;
@end

@interface CNContactStore (ChangeHistory)
@property (nullable, readonly, copy, nonatomic) NSData *currentHistoryToken;
- (nullable CNFetchResult<NSEnumerator<CNChangeHistoryEvent *> *> *)enumeratorForChangeHistoryFetchRequest:(CNChangeHistoryFetchRequest *)request
                                                                                                    error:(NSError **)error;
@end

NS_ASSUME_NONNULL_END

#endif
