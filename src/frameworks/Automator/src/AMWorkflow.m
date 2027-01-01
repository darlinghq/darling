/*
 This file is part of Darling.

 Copyright (C) 2019 Lubos Dolezel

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

#import <Automator/AMWorkflow.h>
#import <Automator/AMWorkflowPersonality.h>
#import <Automator/AMWorkflowMetaData.h>
#import <darling-stub-forwarding.h>
#include <objc/runtime.h>

@interface AMWorkflowMetaData (DarlingPrivate)
- (AMWorkflowPersonality *)personality;
- (void)setPersonality:(AMWorkflowPersonality *)personality;
@end

static char kWorkflowMetaDataKey;
static char kHasUnsavedChangesKey;

@implementation AMWorkflow

@synthesize fileURL = _fileURL;

static NSError *AMWorkflowUnsupportedError(void)
{
    return [NSError errorWithDomain: NSCocoaErrorDomain code: NSFeatureUnsupportedError userInfo: nil];
}

// SPI. GUESS: new workflows start with default metadata (which holds the general personality).
- (instancetype)init
{
    self = [super init];
    if (self) {
        AMWorkflowMetaData *metaData = [[AMWorkflowMetaData alloc] init];
        objc_setAssociatedObject(self, &kWorkflowMetaDataKey,
            metaData, OBJC_ASSOCIATION_RETAIN);
        [metaData release];
    }
    return self;
}

- (void)dealloc
{
    [_fileURL release];
    [super dealloc];
}

// SPI. GUESS: private personality, metadata, and dirty-state accessors.
- (AMWorkflowPersonality *)_workflowPersonality
{
    return [[self _workflowMetaData] personality];
}

- (void)_setWorkflowPersonality:(AMWorkflowPersonality *)personality
{
    [[self _workflowMetaData] setPersonality: personality];
}

- (AMWorkflowMetaData *)_workflowMetaData
{
    return objc_getAssociatedObject(self, &kWorkflowMetaDataKey);
}

- (BOOL)hasUnsavedChanges
{
    return [objc_getAssociatedObject(self, &kHasUnsavedChangesKey) boolValue];
}

- (void)setHasUnsavedChanges:(BOOL)hasUnsavedChanges
{
    objc_setAssociatedObject(self, &kHasUnsavedChangesKey,
        [NSNumber numberWithBool: hasUnsavedChanges],
        OBJC_ASSOCIATION_RETAIN);
}

- (instancetype)initWithContentsOfURL:(NSURL *)fileURL error:(NSError **)outError
{
    if (outError != NULL)
        *outError = AMWorkflowUnsupportedError();
    [self release];
    return nil;
}

- (BOOL)writeToURL:(NSURL *)fileURL error:(NSError **)outError
{
    if (outError != NULL)
        *outError = AMWorkflowUnsupportedError();
    return NO;
}

- (NSArray *)actions
{
    return [NSArray array];
}

// SPI. GUESS: workflow variables list for KVC bindings; returns an empty array.
- (NSArray *)variables
{
    return [NSArray array];
}

- (NSArray *)loadingErrors
{
    return nil;
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

@end
