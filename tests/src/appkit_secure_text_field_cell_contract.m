/*
 * AppKit secure text field cell mapping contract.
 * Build inside Darling with:
 *   clang -fno-objc-arc -framework AppKit \
 *       tests/src/appkit_secure_text_field_cell_contract.m \
 *       -o /tmp/secure-text-field-cell
 * Run with: /tmp/secure-text-field-cell
 */
#import <AppKit/AppKit.h>
#include <stdio.h>

static int failures;
#define CHECK(condition) do { \
    if (!(condition)) { \
        printf("FAIL line %d: %s\n", __LINE__, #condition); \
        failures++; \
    } \
} while (0)

int main(void)
{
    @autoreleasepool {
        NSTextField *ordinary = [[NSTextField alloc]
                initWithFrame:NSMakeRect(0, 0, 120, 24)];
        NSSecureTextField *secure = [[NSSecureTextField alloc]
                initWithFrame:NSMakeRect(0, 0, 120, 24)];

        CHECK([[NSTextField cellClass] isEqual:[NSTextFieldCell class]]);
        CHECK([[NSSecureTextField cellClass]
                isEqual:[NSSecureTextFieldCell class]]);
        CHECK([[ordinary cell] isMemberOfClass:[NSTextFieldCell class]]);
        CHECK([[secure cell] isMemberOfClass:[NSSecureTextFieldCell class]]);

        // An archived secure field can contain a generic text cell. Decoding
        // must restore the secure cell while preserving the text field setup.
        NSTextFieldCell *genericCell = [[NSTextFieldCell alloc]
                initTextCell:@"private value"];
        [genericCell setEditable:YES];
        [genericCell setSelectable:YES];
        [genericCell setPlaceholderString:@"Password"];
        [secure setCell:genericCell];
        [genericCell release];

        NSData *archive = [NSKeyedArchiver archivedDataWithRootObject:secure];
        NSSecureTextField *decoded =
                [NSKeyedUnarchiver unarchiveObjectWithData:archive];
        CHECK(decoded != nil);
        CHECK([[decoded cell] isMemberOfClass:[NSSecureTextFieldCell class]]);
        CHECK([[decoded stringValue] isEqualToString:@"private value"]);
        CHECK([[decoded cell] isEditable]);
        CHECK([[decoded cell] isSelectable]);
        CHECK([[[decoded cell] placeholderString] isEqualToString:@"Password"]);

        [ordinary release];
        [secure release];
        if (failures)
            printf("FAIL: %d check(s)\n", failures);
        else
            printf("PASS\n");
        return failures ? 1 : 0;
    }
}
