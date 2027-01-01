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

// cocotron's CGPDFDocumentRef is an object that knows whether the owner's rights were given
@interface NSObject (O2PDFDocumentOwner)
- (BOOL)isOwnerUnlocked;
@end

@implementation PDFDocument (Permissions)

- (PDFDocumentPermissions)permissionsStatus
{
    @synchronized (_reader) {
        CGPDFDocumentRef document = [self documentRef];
        if (document == NULL)
            return kPDFDocumentPermissionsOwner;
        // A plain document needs nothing newer from CoreGraphics. A broken /Encrypt is not "encrypted" but permits
        // nothing: User, because nobody gave the owner password (a GUESS, not measured).
        if (![self isEncrypted])
            return [self accessPermissions] == PDFAllPermissions ? kPDFDocumentPermissionsOwner
                                                                 : kPDFDocumentPermissionsUser;
        if ([(id)document isOwnerUnlocked])
            return kPDFDocumentPermissionsOwner;
        return [self isLocked] ? kPDFDocumentPermissionsNone : kPDFDocumentPermissionsUser;
    }
}

- (PDFAccessPermissions)accessPermissions
{
    // Under the reader's lock: unlockWithPassword: locks the document for a moment when it tries a wrong password.
    @synchronized (_reader) {
        CGPDFDocumentRef document = [self documentRef];
        if (document == NULL)
            return PDFAllPermissions; // a new document, as on macOS
        // An /Encrypt that is not a dictionary is not "encrypted", and CoreGraphics allows nothing there.
        if (![self isEncrypted])
            return CGPDFDocumentAllowsPrinting(document) && CGPDFDocumentAllowsCopying(document) ? PDFAllPermissions : 0;
        return (PDFAccessPermissions)CGPDFDocumentGetAccessPermissions(document);
    }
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
// GUESS: the return type, the argument types, and that the number is PDFAccessPermissions bits. In an encrypted
// document other bits are refused, and so is 0 unless everything is permitted. There is no password sheet yet, so
// the window is not used.
- (BOOL)checkForPermissions:(NSUInteger)permissions windowForSheet:(id)window
{
    PDFAccessPermissions access = [self accessPermissions];
    BOOL encrypted = [self isEncrypted];
    if (encrypted && permissions != 0 ? (permissions & ~access) == 0 : access == PDFAllPermissions)
        return YES;

    static dispatch_once_t once;
    dispatch_once(&once, ^{
        NSLog(@"PDFDocument: refused what the document does not permit (asked for %lu); no password sheet yet",
            (unsigned long)permissions);
    });
    return NO;
}

@end
