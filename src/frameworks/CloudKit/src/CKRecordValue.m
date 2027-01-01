/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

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

#import <CloudKit/CloudKit.h>

// CKRecordValue.h, CKAsset.h and CKReference.h declare these conformances in categories. The runtime records them
// only for a category that is implemented, and nothing warns about a missing one: without these, conformsToProtocol:
// answers NO and Swift's `as! CKRecordValue` aborts.
@implementation NSString (CKRecordValue)
@end
@implementation NSNumber (CKRecordValue)
@end
@implementation NSArray (CKRecordValue)
@end
@implementation NSDate (CKRecordValue)
@end
@implementation NSData (CKRecordValue)
@end
@implementation CLLocation (CKRecordValue)
@end
@implementation CKAsset (CKRecordValue)
@end
@implementation CKReference (CKRecordValue)
@end
