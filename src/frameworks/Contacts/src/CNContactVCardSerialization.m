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

#import <Contacts/CNContactVCardSerialization.h>
#import "CNContactInternal.h"
#import "CNVCardInternal.h"
#import <darling-stub-forwarding.h>

// 64-bit only, like CNContact. The 32-bit slice keeps the forwarding stub.
#if __LP64__

@implementation CNContactVCardSerialization

+ (id<CNKeyDescriptor>)descriptorForRequiredKeys
{
	return CNContactDescriptorForKeys(@[CNContactTypeKey, CNContactNamePrefixKey, CNContactGivenNameKey, CNContactMiddleNameKey, CNContactFamilyNameKey,
		CNContactPreviousFamilyNameKey, CNContactNameSuffixKey, CNContactNicknameKey, CNContactOrganizationNameKey, CNContactDepartmentNameKey,
		CNContactJobTitleKey, CNContactPhoneticGivenNameKey, CNContactPhoneticMiddleNameKey, CNContactPhoneticFamilyNameKey,
		CNContactPhoneticOrganizationNameKey, CNContactBirthdayKey, CNContactNonGregorianBirthdayKey, CNContactPhoneNumbersKey, CNContactEmailAddressesKey,
		CNContactPostalAddressesKey, CNContactDatesKey, CNContactUrlAddressesKey, CNContactRelationsKey, CNContactSocialProfilesKey,
		CNContactInstantMessageAddressesKey]);
}

+ (NSData *)dataWithContacts:(NSArray *)contacts error:(NSError **)error
{
	NSMutableString *text = [NSMutableString string];
	for (CNContact *contact in contacts)
		[text appendString:CNVCardStringFromContact(contact)];
	return [text dataUsingEncoding:NSUTF8StringEncoding allowLossyConversion:YES];
}

// QUIRK: data without a vCard gives no contacts and no error. Undocumented; black-box observation on macOS 26.7.3 (tier 2).
// Test: tests/src/contacts_vcard.m
+ (NSArray *)contactsWithData:(NSData *)data error:(NSError **)error
{
	const unsigned char *bytes = [data bytes];
	BOOL wide = [data length] >= 2 && (bytes[0] == 0 || bytes[1] == 0 || (bytes[0] == 0xFF && bytes[1] == 0xFE) || (bytes[0] == 0xFE && bytes[1] == 0xFF));
	NSStringEncoding encoding = NSUTF8StringEncoding;
	if (wide)
		encoding = bytes[0] == 0 ? NSUTF16BigEndianStringEncoding : (bytes[1] == 0 ? NSUTF16LittleEndianStringEncoding : NSUTF16StringEncoding);
	NSString *text = [[[NSString alloc] initWithData:data encoding:encoding] autorelease];
	if (text == nil)
		text = [[[NSString alloc] initWithData:data encoding:NSISOLatin1StringEncoding] autorelease];
	return CNContactsFromVCardString(text);
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

@end

#else

// The methods of the public header have no implementation in the 32-bit stub.
#pragma clang diagnostic ignored "-Wincomplete-implementation"

@implementation CNContactVCardSerialization

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

@end

#endif
