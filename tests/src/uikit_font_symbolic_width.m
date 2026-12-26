/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Asking a font descriptor for bold or italic keeps the normal width, also when
 * the family has condensed and expanded faces.
 */
#import <UIKit/UIKit.h>
#include <stdio.h>

int main(void)
{
    @autoreleasepool {
        UIFont *system = [UIFont systemFontOfSize:17];
        NSString *families[] = { system.familyName, [UIFont fontWithName:@"Helvetica" size:17].familyName };
        for (int i = 0; i < 2; i++) {
            UIFont *base = [UIFont fontWithDescriptor:[[UIFontDescriptor fontDescriptorWithFontAttributes:
                @{ @"NSFontFamilyAttribute": families[i] }] fontDescriptorWithSymbolicTraits:0] size:17];
            const UIFontDescriptorSymbolicTraits traits[] = { UIFontDescriptorTraitBold, UIFontDescriptorTraitItalic,
                UIFontDescriptorTraitBold | UIFontDescriptorTraitItalic };
            for (int j = 0; j < 3; j++) {
                UIFont *font = [UIFont fontWithDescriptor:[base.fontDescriptor fontDescriptorWithSymbolicTraits:traits[j]] size:17];
                UIFontDescriptorSymbolicTraits got = font.fontDescriptor.symbolicTraits;
                if (got & (UIFontDescriptorTraitCondensed | UIFontDescriptorTraitExpanded)) {
                    fprintf(stderr, "FAIL: %s asked %x is %s\n", families[i].UTF8String, traits[j], font.fontName.UTF8String);
                    return 1;
                }
            }
        }
    }
    puts("PASS");
    return 0;
}
