/*
 This file is part of Darling.

 Copyright (C) 2026 Darling developers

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

#import <Accessibility/Accessibility.h>
#import <Foundation/Foundation.h>
#include <stdio.h>

static int failures = 0;

#define CHECK(cond) do { \
    if (!(cond)) { \
        printf("FAIL line %d: %s\n", __LINE__, #cond); \
        failures++; \
    } \
} while (0)

@interface AXTestContentProvider : NSObject <AXCustomContentProvider>
{
@private
    NSArray<AXCustomContent *> *_accessibilityCustomContent;
}
@end

@implementation AXTestContentProvider

- (NSArray<AXCustomContent *> *)accessibilityCustomContent
{
    return [[_accessibilityCustomContent copy] autorelease];
}

- (void)setAccessibilityCustomContent:(NSArray<AXCustomContent *> *)accessibilityCustomContent
{
    if (_accessibilityCustomContent != accessibilityCustomContent) {
        [_accessibilityCustomContent release];
        _accessibilityCustomContent = [accessibilityCustomContent copy];
    }
}

- (void)dealloc
{
    [_accessibilityCustomContent release];
    [super dealloc];
}

@end

static void test_string_factory(void)
{
    NSMutableString *mutableLabel = [NSMutableString stringWithString:@"Orientation"];
    NSMutableString *mutableValue = [NSMutableString stringWithString:@"Portrait"];

    AXCustomContent *content = [AXCustomContent customContentWithLabel:mutableLabel value:mutableValue];
    CHECK(content != nil);
    CHECK([content.label isEqualToString:@"Orientation"]);
    CHECK([content.value isEqualToString:@"Portrait"]);
    CHECK([content.attributedLabel.string isEqualToString:@"Orientation"]);
    CHECK([content.attributedValue.string isEqualToString:@"Portrait"]);
    CHECK(content.importance == AXCustomContentImportanceDefault);

    [mutableLabel setString:@"MutatedLabel"];
    [mutableValue setString:@"MutatedValue"];
    CHECK([content.label isEqualToString:@"Orientation"]);
    CHECK([content.value isEqualToString:@"Portrait"]);
    CHECK([content.attributedLabel.string isEqualToString:@"Orientation"]);
    CHECK([content.attributedValue.string isEqualToString:@"Portrait"]);

    content.importance = AXCustomContentImportanceHigh;
    CHECK(content.importance == AXCustomContentImportanceHigh);
}

static void test_attributed_factory_and_copy(void)
{
    NSDictionary *labelAttrs = @{ @"AXRole": @"heading", @"AXWeight": @2 };
    NSDictionary *valueAttrs = @{ @"AXUnit": @"px" };

    NSMutableAttributedString *attrLabel = [[[NSMutableAttributedString alloc] initWithString:@"Dimensions" attributes:labelAttrs] autorelease];
    NSMutableAttributedString *attrValue = [[[NSMutableAttributedString alloc] initWithString:@"1920x1080" attributes:valueAttrs] autorelease];

    AXCustomContent *content = [AXCustomContent customContentWithAttributedLabel:attrLabel attributedValue:attrValue];
    CHECK(content != nil);
    CHECK([content.label isEqualToString:@"Dimensions"]);
    CHECK([content.value isEqualToString:@"1920x1080"]);

    [attrLabel replaceCharactersInRange:NSMakeRange(0, attrLabel.length) withString:@"Changed"];
    [attrValue replaceCharactersInRange:NSMakeRange(0, attrValue.length) withString:@"0x0"];
    CHECK([content.label isEqualToString:@"Dimensions"]);
    CHECK([content.value isEqualToString:@"1920x1080"]);

    NSRange effRange = NSMakeRange(0, 0);
    NSDictionary *storedLabelAttrs = [content.attributedLabel attributesAtIndex:0 effectiveRange:&effRange];
    CHECK([storedLabelAttrs isEqualToDictionary:labelAttrs]);
    CHECK(effRange.location == 0 && effRange.length == [@"Dimensions" length]);

    NSDictionary *storedValueAttrs = [content.attributedValue attributesAtIndex:0 effectiveRange:&effRange];
    CHECK([storedValueAttrs isEqualToDictionary:valueAttrs]);
    CHECK(effRange.location == 0 && effRange.length == [@"1920x1080" length]);

    content.importance = AXCustomContentImportanceHigh;
    AXCustomContent *copy = [[content copy] autorelease];
    CHECK(copy != nil);
    CHECK([copy isEqual:content]);
    CHECK(copy.hash == content.hash);
    CHECK(copy.importance == AXCustomContentImportanceHigh);
    CHECK([[copy.attributedLabel attributesAtIndex:0 effectiveRange:NULL] isEqualToDictionary:labelAttrs]);

    copy.importance = AXCustomContentImportanceDefault;
    CHECK(content.importance == AXCustomContentImportanceHigh);
    CHECK(![copy isEqual:content]);
}

static void test_equality_and_nil_safety(void)
{
    AXCustomContent *plain = [AXCustomContent customContentWithLabel:@"Size" value:@"4 MB"];
    NSAttributedString *attrL = [[[NSAttributedString alloc] initWithString:@"Size"] autorelease];
    NSAttributedString *attrV = [[[NSAttributedString alloc] initWithString:@"4 MB"] autorelease];
    AXCustomContent *attr = [AXCustomContent customContentWithAttributedLabel:attrL attributedValue:attrV];

    CHECK([plain isEqual:attr]);
    CHECK(plain.hash == attr.hash);
    CHECK(![plain isEqual:nil]);
    CHECK(![plain isEqual:@"Size"]);

    NSAttributedString *styledL = [[[NSAttributedString alloc] initWithString:@"Size" attributes:@{ @"AXTag": @1 }] autorelease];
    AXCustomContent *styled = [AXCustomContent customContentWithAttributedLabel:styledL attributedValue:attrV];
    CHECK(![plain isEqual:styled]);

    AXCustomContent *diffValue = [AXCustomContent customContentWithLabel:@"Size" value:@"8 MB"];
    CHECK(![plain isEqual:diffValue]);

    NSAttributedString *styledV1 = [[[NSAttributedString alloc] initWithString:@"4 MB" attributes:@{ @"AXUnit": @"MB" }] autorelease];
    NSAttributedString *styledV2 = [[[NSAttributedString alloc] initWithString:@"4 MB" attributes:@{ @"AXUnit": @"MiB" }] autorelease];
    AXCustomContent *attrVal1 = [AXCustomContent customContentWithAttributedLabel:attrL attributedValue:styledV1];
    AXCustomContent *attrVal2 = [AXCustomContent customContentWithAttributedLabel:attrL attributedValue:styledV2];
    CHECK(![plain isEqual:attrVal1]);
    CHECK(![attrVal1 isEqual:attrVal2]);
    NSMutableAttributedString *mutableAttrVal = [[[NSMutableAttributedString alloc] initWithString:@"4 MB" attributes:@{ @"AXUnit": @"MB" }] autorelease];
    AXCustomContent *fromMutableAttrVal = [AXCustomContent customContentWithAttributedLabel:attrL attributedValue:mutableAttrVal];
    [mutableAttrVal replaceCharactersInRange:NSMakeRange(0, mutableAttrVal.length) withString:@"99 GB"];
    CHECK([fromMutableAttrVal.attributedValue isEqualToAttributedString:styledV1]);
    CHECK([fromMutableAttrVal.attributedValue classForCoder] == [NSAttributedString class]);

    NSString *nilString = nil;
    AXCustomContent *nilPlain = [AXCustomContent customContentWithLabel:nilString value:nilString];
    CHECK(nilPlain != nil);
    CHECK([nilPlain.label isEqualToString:@""]);
    CHECK([nilPlain.value isEqualToString:@""]);
    CHECK([nilPlain.attributedLabel.string isEqualToString:@""]);
    CHECK([nilPlain.attributedValue.string isEqualToString:@""]);

    NSAttributedString *nilAttrString = nil;
    AXCustomContent *nilAttr = [AXCustomContent customContentWithAttributedLabel:nilAttrString attributedValue:nilAttrString];
    CHECK(nilAttr != nil);
    CHECK([nilPlain isEqual:nilAttr]);
}

static void test_secure_coding(void)
{
    CHECK([AXCustomContent supportsSecureCoding]);

    NSAttributedString *attrLabel = [[[NSAttributedString alloc] initWithString:@"Shutter" attributes:@{ @"AXTone": @"warm" }] autorelease];
    NSAttributedString *attrValue = [[[NSAttributedString alloc] initWithString:@"1/250s" attributes:@{ @"AXPrecision": @1 }] autorelease];
    AXCustomContent *original = [AXCustomContent customContentWithAttributedLabel:attrLabel attributedValue:attrValue];
    original.importance = AXCustomContentImportanceHigh;

    NSError *archiveError = nil;
    NSData *data = [NSKeyedArchiver archivedDataWithRootObject:original requiringSecureCoding:YES error:&archiveError];
    CHECK(data != nil);
    CHECK(archiveError == nil);

    NSError *unarchiveError = nil;
    AXCustomContent *decoded = [NSKeyedUnarchiver unarchivedObjectOfClass:[AXCustomContent class] fromData:data error:&unarchiveError];
    CHECK(decoded != nil);
    CHECK(unarchiveError == nil);
    CHECK([decoded isEqual:original]);
    CHECK(decoded.importance == AXCustomContentImportanceHigh);
    CHECK([[decoded.attributedLabel attributesAtIndex:0 effectiveRange:NULL] isEqualToDictionary:@{ @"AXTone": @"warm" }]);
    CHECK([[decoded.attributedValue attributesAtIndex:0 effectiveRange:NULL] isEqualToDictionary:@{ @"AXPrecision": @1 }]);

    // Corrupt/empty archive must fail cleanly without crashing.
    NSKeyedArchiver *emptyArchiver = [[[NSKeyedArchiver alloc] initRequiringSecureCoding:YES] autorelease];
    [emptyArchiver finishEncoding];
    NSError *corruptError = nil;
    AXCustomContent *emptyDecoded = [NSKeyedUnarchiver unarchivedObjectOfClass:[AXCustomContent class] fromData:emptyArchiver.encodedData error:&corruptError];
    CHECK(emptyDecoded == nil);

    // Wrong class and out-of-range importance in an archive must be rejected safely.
    NSKeyedArchiver *badClassArchiver = [[[NSKeyedArchiver alloc] initRequiringSecureCoding:NO] autorelease];
    [badClassArchiver encodeObject:@42 forKey:@"attributedLabel"];
    [badClassArchiver encodeObject:@"valid" forKey:@"attributedValue"];
    [badClassArchiver encodeInteger:-7 forKey:@"importance"];
    [badClassArchiver finishEncoding];

    NSKeyedUnarchiver *badUnarchiver = [[[NSKeyedUnarchiver alloc] initForReadingFromData:badClassArchiver.encodedData error:NULL] autorelease];
    badUnarchiver.requiresSecureCoding = NO;
    AXCustomContent *badDecoded = [[[AXCustomContent alloc] initWithCoder:badUnarchiver] autorelease];
    CHECK(badDecoded == nil);
    [badUnarchiver finishDecoding];

    NSKeyedUnarchiver *badSecureUnarchiver = [[[NSKeyedUnarchiver alloc] initForReadingFromData:badClassArchiver.encodedData error:NULL] autorelease];
    badSecureUnarchiver.requiresSecureCoding = YES;
    AXCustomContent *badSecureDecoded = nil;
    @try {
        badSecureDecoded = [[[AXCustomContent alloc] initWithCoder:badSecureUnarchiver] autorelease];
    } @catch (NSException *exception) {
        badSecureDecoded = nil;
    }
    CHECK(badSecureDecoded == nil);
    [badSecureUnarchiver finishDecoding];

    // Explicit nil on primary attributed key must not fall back to plain label/value.
    NSKeyedArchiver *explicitNilArchiver = [[[NSKeyedArchiver alloc] initRequiringSecureCoding:YES] autorelease];
    [explicitNilArchiver encodeObject:nil forKey:@"attributedLabel"];
    [explicitNilArchiver encodeObject:@"FallbackLabel" forKey:@"label"];
    [explicitNilArchiver encodeObject:@"FallbackValue" forKey:@"value"];
    [explicitNilArchiver finishEncoding];

    NSKeyedUnarchiver *explicitNilUnarchiver = [[[NSKeyedUnarchiver alloc] initForReadingFromData:explicitNilArchiver.encodedData error:NULL] autorelease];
    explicitNilUnarchiver.requiresSecureCoding = YES;
    AXCustomContent *explicitNilDecoded = [[[AXCustomContent alloc] initWithCoder:explicitNilUnarchiver] autorelease];
    CHECK(explicitNilDecoded == nil);
    [explicitNilUnarchiver finishDecoding];

    // String fallback and out-of-range importance clamp cleanly.
    NSKeyedArchiver *fallbackArchiver = [[[NSKeyedArchiver alloc] initRequiringSecureCoding:YES] autorelease];
    [fallbackArchiver encodeObject:@"ISO" forKey:@"label"];
    [fallbackArchiver encodeObject:@"400" forKey:@"value"];
    [fallbackArchiver encodeInteger:999 forKey:@"importance"];
    [fallbackArchiver finishEncoding];

    NSKeyedUnarchiver *fallbackUnarchiver = [[[NSKeyedUnarchiver alloc] initForReadingFromData:fallbackArchiver.encodedData error:NULL] autorelease];
    fallbackUnarchiver.requiresSecureCoding = YES;
    AXCustomContent *fallbackDecoded = [[[AXCustomContent alloc] initWithCoder:fallbackUnarchiver] autorelease];
    [fallbackUnarchiver finishDecoding];
    CHECK(fallbackDecoded != nil);
    CHECK([fallbackDecoded.label isEqualToString:@"ISO"]);
    CHECK([fallbackDecoded.value isEqualToString:@"400"]);
    CHECK(fallbackDecoded.importance == AXCustomContentImportanceDefault);
}

static void test_provider_protocol(void)
{
    AXTestContentProvider *provider = [[[AXTestContentProvider alloc] init] autorelease];
    AXCustomContent *item = [AXCustomContent customContentWithLabel:@"Status" value:@"Ready"];
    provider.accessibilityCustomContent = @[ item ];
    CHECK(provider.accessibilityCustomContent.count == 1);
    CHECK([provider.accessibilityCustomContent.firstObject isEqual:item]);
    CHECK([provider conformsToProtocol:@protocol(AXCustomContentProvider)]);
}

int main(void)
{
    @autoreleasepool {
        test_string_factory();
        test_attributed_factory_and_copy();
        test_equality_and_nil_safety();
        test_secure_coding();
        test_provider_protocol();
    }

    if (failures == 0) {
        printf("PASS: accessibility_custom_content\n");
    }
    return failures == 0 ? 0 : 1;
}
