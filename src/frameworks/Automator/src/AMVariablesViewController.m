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

#import <Automator/AMVariablesViewController.h>
#import <darling-stub-forwarding.h>

@implementation AMVariablesViewController

@synthesize _tableView = __tableView;
@synthesize _arrayController = __arrayController;

- (NSArrayController *)arrayController
{
    return __arrayController;
}

- (id)variableController
{
    return nil;
}

// SPI. GUESS: KVC-compliant variables accessor forwarding to representedObject when available.
+ (NSSet *)keyPathsForValuesAffectingVariables
{
    return [NSSet setWithObject: @"representedObject"];
}

- (NSArray *)variables
{
    id represented = [self representedObject];
    if (represented != nil && represented != self &&
        [represented respondsToSelector: @selector(variables)]) {
        NSArray *vars = [represented performSelector: @selector(variables)];
        if (vars != nil)
            return vars;
    }
    return [NSArray array];
}

- (void)awakeFromNib
{
}

- (void)reloadData
{
    [__tableView reloadData];
}

- (void)selectVariable:(id)sender
{
    (void)sender;
}

- (void)doDoubleClickInTableView:(id)sender
{
    (void)sender;
}

- (void)makeNewVariable:(id)sender
{
    (void)sender;
}

- (BOOL)tableView:(NSTableView *)tableView acceptDrop:(id<NSDraggingInfo>)info row:(NSInteger)row dropOperation:(NSTableViewDropOperation)dropOperation
{
    (void)tableView;
    (void)info;
    (void)row;
    (void)dropOperation;
    return NO;
}

- (NSDragOperation)tableView:(NSTableView *)tableView validateDrop:(id<NSDraggingInfo>)info proposedRow:(NSInteger)row proposedDropOperation:(NSTableViewDropOperation)dropOperation
{
    (void)tableView;
    (void)info;
    (void)row;
    (void)dropOperation;
    return NSDragOperationNone;
}

- (BOOL)tableView:(NSTableView *)tableView writeRowsWithIndexes:(NSIndexSet *)rowIndexes toPasteboard:(NSPasteboard *)pboard
{
    (void)tableView;
    (void)rowIndexes;
    (void)pboard;
    return NO;
}

- (BOOL)tokenFieldCell:(NSTokenFieldCell *)tokenFieldCell hasMenuForRepresentedObject:(id)representedObject
{
    (void)tokenFieldCell;
    (void)representedObject;
    return NO;
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector:aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector:aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

@end
