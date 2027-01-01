/*
 This file is part of Darling.

 Copyright (C) 2027 Cristian Magherusan-Stanciu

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

#import <PDFKit/PDFDocument.h>
#import <dispatch/dispatch.h>

static const PDFAccessPermissions PDFAllPermissions = 0xFF;

@implementation PDFDocument (Permissions)

- (PDFAccessPermissions)accessPermissions
{
    if (![self isEncrypted])
        return PDFAllPermissions;
    return (PDFAccessPermissions)CGPDFDocumentGetAccessPermissions([self documentRef]);
}

- (BOOL)allowsDocumentChanges
{
    return ([self accessPermissions] & PDFAllowsDocumentChanges) != 0;
}

- (BOOL)allowsDocumentAssembly
{
    return ([self accessPermissions] & PDFAllowsDocumentAssembly) != 0;
}

- (BOOL)allowsContentAccessibility
{
    return ([self accessPermissions] & PDFAllowsContentAccessibility) != 0;
}

- (BOOL)allowsCommenting
{
    return ([self accessPermissions] & PDFAllowsCommenting) != 0;
}

- (BOOL)allowsFormFieldEntry
{
    return ([self accessPermissions] & PDFAllowsFormFieldEntry) != 0;
}

// Private. Preview sends it before it changes a document (seen at run time: the selector only). The behaviour is ours.
// GUESS: the number is PDFAccessPermissions bits; in an encrypted document any other bit is refused. There is no
// password sheet yet, so the window is not used.
- (BOOL)checkForPermissions:(NSUInteger)permissions windowForSheet:(id)window
{
    if (![self isEncrypted])
        return YES;
    if (![self isLocked] && (permissions & ~[self accessPermissions]) == 0)
        return YES;

    static dispatch_once_t once;
    dispatch_once(&once, ^{
        NSLog(@"PDFDocument: refused what the encrypted document does not permit (asked for %lu); no password sheet yet",
            (unsigned long)permissions);
    });
    return NO;
}

@end
