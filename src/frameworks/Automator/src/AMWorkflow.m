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

@interface AMWorkflowPersonality (DarlingPrivate)
+ (AMWorkflowPersonality *)generalWorkflowPersonality;
@end

static char kWorkflowPersonalityKey;
static char kWorkflowMetaDataKey;
static char kHasUnsavedChangesKey;

@implementation AMWorkflow

@synthesize fileURL = _fileURL;

static NSError *AMWorkflowUnsupportedError(void)
{
    return [NSError errorWithDomain: NSCocoaErrorDomain code: NSFeatureUnsupportedError userInfo: nil];
}

// SPI. GUESS: new workflows start with the general personality and default metadata.
- (instancetype)init
{
    self = [super init];
    if (self) {
        objc_setAssociatedObject(self, &kWorkflowPersonalityKey,
            [AMWorkflowPersonality generalWorkflowPersonality],
            OBJC_ASSOCIATION_RETAIN);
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
    return objc_getAssociatedObject(self, &kWorkflowPersonalityKey);
}

- (void)_setWorkflowPersonality:(AMWorkflowPersonality *)personality
{
    objc_setAssociatedObject(self, &kWorkflowPersonalityKey, personality,
        OBJC_ASSOCIATION_RETAIN);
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
    return @[];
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
