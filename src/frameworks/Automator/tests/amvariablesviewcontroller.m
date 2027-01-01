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
#include <stdlib.h>
#include <string.h>

@interface AMVCReloadCountingTableView : NSTableView
{
    NSInteger _reloadCount;
}
- (NSInteger)reloadCount;
@end

@implementation AMVCReloadCountingTableView
- (void)reloadData
{
    _reloadCount++;
}
- (NSInteger)reloadCount
{
    return _reloadCount;
}
@end

static int fail(const char *msg)
{
    printf("FAIL: amvariablesviewcontroller: %s\n", msg);
    return 1;
}

static Method requireMethod(Class cls, const char *selName, const char *expectedRet, const char *what)
{
    SEL sel = sel_registerName(selName);
    Method m = class_getInstanceMethod(cls, sel);
    if (!m) {
        printf("FAIL: amvariablesviewcontroller: missing method %s\n", what);
        return NULL;
    }
    char *ret = method_copyReturnType(m);
    BOOL match = (ret && strcmp(ret, expectedRet) == 0);
    free(ret);
    if (!match) {
        printf("FAIL: amvariablesviewcontroller: unexpected return encoding for %s\n", what);
        return NULL;
    }
    return m;
}

int main(void)
{
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
    NSViewController *vc = nil;
    AMVCReloadCountingTableView *tv = nil;
    NSArrayController *ac = nil;
    int rc = 0;

    void *h = dlopen("/System/Library/Frameworks/Automator.framework/Automator", RTLD_NOW);
    if (!h) {
        printf("FAIL: amvariablesviewcontroller: dlopen failed: %s\n", dlerror());
        rc = 1;
        goto done;
    }

    Class cls = NSClassFromString(@"AMVariablesViewController");
    if (!cls) {
        rc = fail("AMVariablesViewController class missing");
        goto done;
    }

    if (class_getSuperclass(cls) != [NSViewController class]) {
        rc = fail("superclass is not NSViewController");
        goto done;
    }

    Protocol *tokProto = objc_getProtocol("NSTokenFieldCellDelegate");
    if (!tokProto || !class_conformsToProtocol(cls, tokProto)) {
        rc = fail("does not conform to NSTokenFieldCellDelegate");
        goto done;
    }

    Method mSetTV = requireMethod(cls, "set_tableView:", @encode(void), "set_tableView:");
    Method mGetTV = requireMethod(cls, "_tableView", @encode(id), "_tableView");
    Method mSetAC = requireMethod(cls, "set_arrayController:", @encode(void), "set_arrayController:");
    Method mGetAC = requireMethod(cls, "_arrayController", @encode(id), "_arrayController");
    Method mArrayCtrl = requireMethod(cls, "arrayController", @encode(id), "arrayController");
    Method mVarCtrl = requireMethod(cls, "variableController", @encode(id), "variableController");
    Method mReload = requireMethod(cls, "reloadData", @encode(void), "reloadData");
    Method mAwake = requireMethod(cls, "awakeFromNib", @encode(void), "awakeFromNib");
    Method mSelect = requireMethod(cls, "selectVariable:", @encode(void), "selectVariable:");
    Method mDoubleClick = requireMethod(cls, "doDoubleClickInTableView:", @encode(void), "doDoubleClickInTableView:");
    Method mMakeNew = requireMethod(cls, "makeNewVariable:", @encode(void), "makeNewVariable:");
    Method mHasMenu = requireMethod(cls, "tokenFieldCell:hasMenuForRepresentedObject:", @encode(BOOL), "tokenFieldCell:hasMenuForRepresentedObject:");
    Method mAcceptDrop = requireMethod(cls, "tableView:acceptDrop:row:dropOperation:", @encode(BOOL), "tableView:acceptDrop:row:dropOperation:");
    Method mValidateDrop = requireMethod(cls, "tableView:validateDrop:proposedRow:proposedDropOperation:", @encode(NSDragOperation), "tableView:validateDrop:proposedRow:proposedDropOperation:");
    Method mWriteRows = requireMethod(cls, "tableView:writeRowsWithIndexes:toPasteboard:", @encode(BOOL), "tableView:writeRowsWithIndexes:toPasteboard:");

    if (!mSetTV || !mGetTV || !mSetAC || !mGetAC || !mArrayCtrl || !mVarCtrl ||
        !mReload || !mAwake || !mSelect || !mDoubleClick || !mMakeNew ||
        !mHasMenu || !mAcceptDrop || !mValidateDrop || !mWriteRows) {
        rc = 1;
        goto done;
    }

    if (method_getImplementation(mAwake) == class_getMethodImplementation([NSViewController class], sel_registerName("awakeFromNib"))) {
        rc = fail("awakeFromNib is not overridden on AMVariablesViewController");
        goto done;
    }

    vc = [[cls alloc] initWithNibName:nil bundle:nil];
    if (!vc) {
        rc = fail("initWithNibName:nil bundle:nil returned nil");
        goto done;
    }

    tv = [[AMVCReloadCountingTableView alloc] initWithFrame:NSMakeRect(0, 0, 10, 10)];
    ac = [[NSArrayController alloc] init];

    ((void (*)(id, SEL, id))method_getImplementation(mSetTV))(vc, sel_registerName("set_tableView:"), tv);
    if (((id (*)(id, SEL))method_getImplementation(mGetTV))(vc, sel_registerName("_tableView")) != tv) {
        rc = fail("_tableView roundtrip failed");
        goto done;
    }

    ((void (*)(id, SEL, id))method_getImplementation(mSetAC))(vc, sel_registerName("set_arrayController:"), ac);
    if (((id (*)(id, SEL))method_getImplementation(mGetAC))(vc, sel_registerName("_arrayController")) != ac) {
        rc = fail("_arrayController roundtrip failed");
        goto done;
    }

    if (((id (*)(id, SEL))method_getImplementation(mArrayCtrl))(vc, sel_registerName("arrayController")) != ac) {
        rc = fail("arrayController getter mismatch");
        goto done;
    }

    if (((id (*)(id, SEL))method_getImplementation(mVarCtrl))(vc, sel_registerName("variableController")) != nil) {
        rc = fail("variableController expected nil");
        goto done;
    }

    ((void (*)(id, SEL))method_getImplementation(mReload))(vc, sel_registerName("reloadData"));
    if ([tv reloadCount] != 1) {
        rc = fail("reloadData did not forward to _tableView");
        goto done;
    }

    ((void (*)(id, SEL))method_getImplementation(mAwake))(vc, sel_registerName("awakeFromNib"));
    ((void (*)(id, SEL, id))method_getImplementation(mSelect))(vc, sel_registerName("selectVariable:"), nil);
    ((void (*)(id, SEL, id))method_getImplementation(mDoubleClick))(vc, sel_registerName("doDoubleClickInTableView:"), nil);
    ((void (*)(id, SEL, id))method_getImplementation(mMakeNew))(vc, sel_registerName("makeNewVariable:"), nil);

    if (((BOOL (*)(id, SEL, id, id))method_getImplementation(mHasMenu))(vc, sel_registerName("tokenFieldCell:hasMenuForRepresentedObject:"), nil, nil) != NO) {
        rc = fail("tokenFieldCell:hasMenuForRepresentedObject: expected NO");
        goto done;
    }

    if (((BOOL (*)(id, SEL, id, id, NSInteger, NSTableViewDropOperation))method_getImplementation(mAcceptDrop))(vc, sel_registerName("tableView:acceptDrop:row:dropOperation:"), tv, nil, 0, NSTableViewDropOn) != NO) {
        rc = fail("tableView:acceptDrop:row:dropOperation: expected NO");
        goto done;
    }

    if (((NSDragOperation (*)(id, SEL, id, id, NSInteger, NSTableViewDropOperation))method_getImplementation(mValidateDrop))(vc, sel_registerName("tableView:validateDrop:proposedRow:proposedDropOperation:"), tv, nil, 0, NSTableViewDropOn) != NSDragOperationNone) {
        rc = fail("tableView:validateDrop:proposedRow:proposedDropOperation: expected NSDragOperationNone");
        goto done;
    }

    if (((BOOL (*)(id, SEL, id, id, id))method_getImplementation(mWriteRows))(vc, sel_registerName("tableView:writeRowsWithIndexes:toPasteboard:"), tv, nil, nil) != NO) {
        rc = fail("tableView:writeRowsWithIndexes:toPasteboard: expected NO");
        goto done;
    }

    printf("PASS: amvariablesviewcontroller\n");

done:
    [ac release];
    [tv release];
    [vc release];
    [pool drain];
    return rc;
}
