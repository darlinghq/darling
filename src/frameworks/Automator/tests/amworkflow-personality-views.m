// CFLAGS: -framework Foundation -framework AppKit
/*
 This file is part of Darling.

 Copyright (C) 2026 Darling contributors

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

#import <AppKit/AppKit.h>
#include <dlfcn.h>
#include <stdio.h>

@interface AMTrackedDummy : NSObject {
@public
    BOOL *deallocated;
}
@end

@implementation AMTrackedDummy
- (void)dealloc
{
    if (deallocated != NULL)
        *deallocated = YES;
    [super dealloc];
}
@end

static int failures = 0;

static void report(int cond, const char *desc)
{
    if (cond) {
        printf("PASS: %s\n", desc);
    } else {
        printf("FAIL: %s\n", desc);
        failures++;
    }
}

@interface NSObject (AMTestSPI)
+ (id)generalWorkflowPersonality;
- (id)_workflowPersonality;
- (void)_setWorkflowPersonality:(id)personality;
- (id)_workflowMetaData;
- (BOOL)hasUnsavedChanges;
- (void)setHasUnsavedChanges:(BOOL)flag;
@end

int main(void)
{
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];

    void *h = dlopen("/System/Library/Frameworks/Automator.framework/Automator", RTLD_NOW);
    report(h != NULL, "Automator.framework loads");
    if (!h) {
        printf("dlopen error: %s\n", dlerror());
        [pool drain];
        return 1;
    }

    Class glossyClass = NSClassFromString(@"AMGlossyStatusView");
    Class splitClass = NSClassFromString(@"AMSplitView");
    Class personalityClass = NSClassFromString(@"AMWorkflowPersonality");
    Class generalClass = NSClassFromString(@"AMGeneralWorkflowPersonality");
    Class metaDataClass = NSClassFromString(@"AMWorkflowMetaData");
    Class workflowClass = NSClassFromString(@"AMWorkflow");

    report(glossyClass != Nil && [glossyClass isSubclassOfClass: [NSView class]],
           "AMGlossyStatusView inherits from NSView");
    report(splitClass != Nil && [splitClass isSubclassOfClass: [NSSplitView class]],
           "AMSplitView inherits from NSSplitView");
    report(personalityClass != Nil && generalClass != Nil &&
           [generalClass isSubclassOfClass: personalityClass],
           "AMGeneralWorkflowPersonality inherits from AMWorkflowPersonality");

    if (glossyClass != Nil && [glossyClass isSubclassOfClass: [NSView class]]) {
        NSView *glossy = [[glossyClass alloc] initWithFrame: NSMakeRect(0, 0, 100, 24)];
        report(glossy != nil && [glossy isKindOfClass: [NSView class]],
               "AMGlossyStatusView instantiates as NSView");
        [glossy release];
    }

    if (splitClass != Nil && [splitClass isSubclassOfClass: [NSSplitView class]]) {
        NSSplitView *split = [[splitClass alloc] initWithFrame: NSMakeRect(0, 0, 200, 200)];
        report(split != nil && [split isKindOfClass: [NSSplitView class]],
               "AMSplitView instantiates as NSSplitView");
        [split release];
    }

    id general = [personalityClass generalWorkflowPersonality];
    report(general != nil && [general isKindOfClass: generalClass],
           "generalWorkflowPersonality returns an AMGeneralWorkflowPersonality instance");

    id workflow = [[workflowClass alloc] init];
    report(workflow != nil, "AMWorkflow instantiates");
    id wfPersonality = [workflow _workflowPersonality];
    report(wfPersonality != nil && [wfPersonality isKindOfClass: generalClass],
           "new AMWorkflow has non-nil AMGeneralWorkflowPersonality");
    id wfMeta = [workflow _workflowMetaData];
    report(wfMeta != nil && [wfMeta isKindOfClass: metaDataClass],
           "new AMWorkflow has non-nil _workflowMetaData");
    report([workflow hasUnsavedChanges] == NO,
           "new AMWorkflow starts with hasUnsavedChanges == NO");

    BOOL firstFreed = NO;
    AMTrackedDummy *custom = [[AMTrackedDummy alloc] init];
    custom->deallocated = &firstFreed;
    [workflow _setWorkflowPersonality: custom];
    [custom release];
    report(!firstFreed, "_setWorkflowPersonality: retains assigned object after caller release");
    {
        NSAutoreleasePool *inner = [[NSAutoreleasePool alloc] init];
        report([workflow _workflowPersonality] == custom,
               "_workflowPersonality returns retained object");
        [workflow _setWorkflowPersonality: nil];
        report([workflow _workflowPersonality] == nil,
               "_setWorkflowPersonality:nil clears personality");
        [inner drain];
    }
    report(firstFreed, "clearing _workflowPersonality releases previous object");

    BOOL secondFreed = NO;
    AMTrackedDummy *custom2 = [[AMTrackedDummy alloc] init];
    custom2->deallocated = &secondFreed;
    [workflow _setWorkflowPersonality: custom2];
    [custom2 release];
    report(!secondFreed, "_setWorkflowPersonality: retains second object");

    [workflow setHasUnsavedChanges: YES];
    report([workflow hasUnsavedChanges] == YES,
           "setHasUnsavedChanges:YES persists");
    [workflow setHasUnsavedChanges: NO];
    report([workflow hasUnsavedChanges] == NO,
           "setHasUnsavedChanges:NO persists");

    [workflow release];
    report(secondFreed, "deallocating AMWorkflow releases retained personality");
    [pool drain];
    return failures == 0 ? 0 : 1;
}
