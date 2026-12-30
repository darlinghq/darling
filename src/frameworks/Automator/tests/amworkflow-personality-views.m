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
#include <objc/runtime.h>
#include <stdio.h>

@interface AMDeallocProbe : NSObject {
@public
    BOOL *deallocated;
}
@end

@implementation AMDeallocProbe
- (void)dealloc
{
    if (deallocated != NULL)
        *deallocated = YES;
    [super dealloc];
}
@end

static char kAMDeallocProbeKey;

static id makeTrackedPersonality(Class personalityClass, BOOL *freedFlag)
{
    id obj = [[personalityClass alloc] init];
    AMDeallocProbe *probe = [[AMDeallocProbe alloc] init];
    probe->deallocated = freedFlag;
    objc_setAssociatedObject(obj, &kAMDeallocProbeKey, probe, OBJC_ASSOCIATION_RETAIN);
    [probe release];
    return obj;
}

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
- (BOOL)isPluginType;
- (instancetype)initWithPersonality:(id)personality;
- (id)personality;
- (void)setPersonality:(id)personality;
- (id)_workflowPersonality;
- (void)_setWorkflowPersonality:(id)personality;
- (id)_workflowMetaData;
- (BOOL)hasUnsavedChanges;
- (void)setHasUnsavedChanges:(BOOL)flag;
- (BOOL)isVerticallyCentered;
- (void)setVerticallyCentered:(BOOL)flag;
- (NSArray *)am_constrainToSuperview;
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
    Class imageTextCellClass = NSClassFromString(@"AMImageTextCell");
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

    report(imageTextCellClass != Nil && [imageTextCellClass isSubclassOfClass: [NSTextFieldCell class]],
           "AMImageTextCell inherits from NSTextFieldCell");
    if (imageTextCellClass != Nil && [imageTextCellClass isSubclassOfClass: [NSTextFieldCell class]]) {
        NSTextFieldCell *cell = [[imageTextCellClass alloc] initTextCell: @"Test"];
        report(cell != nil && [cell isKindOfClass: [NSTextFieldCell class]],
               "AMImageTextCell instantiates as NSTextFieldCell");
        report([cell respondsToSelector: @selector(setVerticallyCentered:)] &&
               [cell respondsToSelector: @selector(isVerticallyCentered)],
               "AMImageTextCell implements verticallyCentered accessors");
        report([cell isVerticallyCentered] == NO,
               "AMImageTextCell starts with isVerticallyCentered == NO");
        [cell setVerticallyCentered: YES];
        report([cell isVerticallyCentered] == YES,
               "AMImageTextCell setVerticallyCentered:YES persists");
        NSTextFieldCell *cellCopy = [cell copy];
        report(cellCopy != nil && [cellCopy isVerticallyCentered] == YES,
               "AMImageTextCell copyWithZone: preserves isVerticallyCentered");
        [cell setVerticallyCentered: NO];
        report([cell isVerticallyCentered] == NO && [cellCopy isVerticallyCentered] == YES,
               "AMImageTextCell setVerticallyCentered:NO persists without mutating copy");
        [cellCopy release];
        [cell setAlignment: NSTextAlignmentCenter];
        report([cell alignment] == NSTextAlignmentCenter,
               "AMImageTextCell inherits NSTextFieldCell alignment");
        [cell setLineBreakMode: NSLineBreakByTruncatingTail];
        report([cell lineBreakMode] == NSLineBreakByTruncatingTail,
               "AMImageTextCell inherits NSTextFieldCell lineBreakMode");
        [cell release];
    }

    {
        NSView *orphan = [[NSView alloc] initWithFrame: NSMakeRect(0, 0, 40, 40)];
        report([orphan respondsToSelector: @selector(am_constrainToSuperview)],
               "NSView respondsToSelector:@selector(am_constrainToSuperview)");
        if ([orphan respondsToSelector: @selector(am_constrainToSuperview)]) {
            NSArray *orphanConstraints = [orphan am_constrainToSuperview];
            report(orphanConstraints == nil && [orphan translatesAutoresizingMaskIntoConstraints] == YES,
                   "am_constrainToSuperview is a no-op without superview");

            NSView *parent = [[NSView alloc] initWithFrame: NSMakeRect(0, 0, 200, 100)];
            [parent addSubview: orphan];
            NSArray *active = [orphan am_constrainToSuperview];
            report([orphan translatesAutoresizingMaskIntoConstraints] == NO,
                   "am_constrainToSuperview disables translatesAutoresizingMaskIntoConstraints");
            report(active != nil && [active count] == 4 && [[parent constraints] count] == 4,
                   "am_constrainToSuperview activates 4 edge constraints on superview");
            unsigned int edgeMask = 0;
            BOOL attrsValid = ([active count] == 4);
            for (NSLayoutConstraint *c in active) {
                if ([c firstItem] != orphan || [c secondItem] != parent ||
                    [c relation] != NSLayoutRelationEqual ||
                    [c multiplier] != 1.0 || [c constant] != 0.0 ||
                    ![c isActive] || [c firstAttribute] != [c secondAttribute]) {
                    attrsValid = NO;
                    break;
                }
                switch ([c firstAttribute]) {
                case NSLayoutAttributeLeading:  edgeMask |= 1u; break;
                case NSLayoutAttributeTrailing: edgeMask |= 2u; break;
                case NSLayoutAttributeTop:      edgeMask |= 4u; break;
                case NSLayoutAttributeBottom:   edgeMask |= 8u; break;
                default: attrsValid = NO; break;
                }
            }
            report(attrsValid && edgeMask == 0xFu,
                   "am_constrainToSuperview pins Leading, Trailing, Top, and Bottom edges to superview");
            [parent release];
        }
        [orphan release];
    }

    id general = [personalityClass generalWorkflowPersonality];
    report(general != nil && [general isKindOfClass: generalClass],
           "generalWorkflowPersonality returns an AMGeneralWorkflowPersonality instance");
    report([general respondsToSelector: @selector(isPluginType)],
           "generalWorkflowPersonality implements isPluginType");
    report([general isPluginType] == NO,
           "generalWorkflowPersonality isPluginType == NO");

    {
        NSAutoreleasePool *metaPool = [[NSAutoreleasePool alloc] init];
        id defaultMeta = [[metaDataClass alloc] init];
        report(defaultMeta != nil && [[defaultMeta personality] isKindOfClass: generalClass],
               "default AMWorkflowMetaData has AMGeneralWorkflowPersonality");
        [defaultMeta release];

        id nilMeta = [[metaDataClass alloc] initWithPersonality: nil];
        report(nilMeta != nil && [nilMeta personality] == nil,
               "AMWorkflowMetaData initWithPersonality:nil keeps nil personality");
        [nilMeta release];

        BOOL metaDummyFreed = NO;
        id customMeta = nil;
        {
            NSAutoreleasePool *inner = [[NSAutoreleasePool alloc] init];
            id metaDummy = makeTrackedPersonality(personalityClass, &metaDummyFreed);
            customMeta = [[metaDataClass alloc] initWithPersonality: metaDummy];
            [metaDummy release];
            report(!metaDummyFreed && [customMeta personality] == metaDummy,
                   "AMWorkflowMetaData initWithPersonality: retains custom personality");
            [customMeta setPersonality: nil];
            report([customMeta personality] == nil,
                   "AMWorkflowMetaData setPersonality:nil clears personality");
            [inner drain];
        }
        report(metaDummyFreed, "clearing AMWorkflowMetaData personality releases it while metadata is alive");

        BOOL metaDeallocFreed = NO;
        {
            NSAutoreleasePool *inner = [[NSAutoreleasePool alloc] init];
            id metaDummy2 = makeTrackedPersonality(personalityClass, &metaDeallocFreed);
            [customMeta setPersonality: metaDummy2];
            [metaDummy2 release];
            report(!metaDeallocFreed && [customMeta personality] == metaDummy2,
                   "AMWorkflowMetaData setPersonality: retains second personality");
            [customMeta release];
            customMeta = nil;
            [inner drain];
        }
        report(metaDeallocFreed, "deallocating AMWorkflowMetaData releases retained personality");
        [metaPool drain];
    }

    BOOL secondFreed = NO;
    {
        NSAutoreleasePool *wfPool = [[NSAutoreleasePool alloc] init];
        id workflow = [[workflowClass alloc] init];
        report(workflow != nil, "AMWorkflow instantiates");
        id wfPersonality = [workflow _workflowPersonality];
        report(wfPersonality != nil && [wfPersonality isKindOfClass: generalClass],
               "new AMWorkflow has non-nil AMGeneralWorkflowPersonality");
        id wfMeta = [workflow _workflowMetaData];
        report(wfMeta != nil && [wfMeta isKindOfClass: metaDataClass],
               "new AMWorkflow has non-nil _workflowMetaData");
        report([wfMeta personality] == wfPersonality,
               "new AMWorkflow _workflowMetaData personality matches _workflowPersonality");
        report([workflow hasUnsavedChanges] == NO,
               "new AMWorkflow starts with hasUnsavedChanges == NO");

        BOOL firstFreed = NO;
        {
            NSAutoreleasePool *inner = [[NSAutoreleasePool alloc] init];
            id custom = makeTrackedPersonality(personalityClass, &firstFreed);
            [workflow _setWorkflowPersonality: custom];
            [custom release];
            report(!firstFreed, "_setWorkflowPersonality: retains assigned object after caller release");
            report([workflow _workflowPersonality] == custom,
                   "_workflowPersonality returns retained object");
            report([[workflow _workflowMetaData] personality] == custom,
                   "_setWorkflowPersonality: updates _workflowMetaData personality");
            [workflow _setWorkflowPersonality: nil];
            report([workflow _workflowPersonality] == nil,
                   "_setWorkflowPersonality:nil clears personality");
            report([[workflow _workflowMetaData] personality] == nil,
                   "_setWorkflowPersonality:nil clears _workflowMetaData personality");
            [inner drain];
        }
        report(firstFreed, "clearing _workflowPersonality releases previous object");

        id custom2 = makeTrackedPersonality(personalityClass, &secondFreed);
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
        [wfPool drain];
    }
    report(secondFreed, "deallocating AMWorkflow releases retained personality");
    [pool drain];
    return failures == 0 ? 0 : 1;
}
