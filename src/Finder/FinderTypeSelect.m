/* Copyright (C) 2026 Lubos Dolezel */

#import "FinderTypeSelect.h"

NSString *FinderTypeSelectCharacters(NSEvent *event)
{
    if (event.modifierFlags & (NSEventModifierFlagCommand | NSEventModifierFlagControl))
        return nil;
    NSString *characters = event.characters;
    NSUInteger length = characters.length;
    for (NSUInteger i = 0; i < length; ++i) {
        unichar character = [characters characterAtIndex:i];
        if (character < ' ' || character == 0x7f
            || (character >= NSUpArrowFunctionKey && character <= NSModeSwitchFunctionKey))
            return nil;
    }
    return length > 0 ? characters : nil;
}

BOOL FinderTypeSelectCanContinue(NSTimeInterval lastTime, NSTimeInterval time)
{
    // GUESS: a pause longer than one second ends a search. This is the same
    // as the table view's timeout; the documentation gives none and it has not been measured.
    return time >= lastTime && time - lastTime <= 1.0;
}

NSString *FinderTypeSelectFold(NSString *text, CFLocaleRef locale)
{
    CFMutableStringRef folded = CFStringCreateMutableCopy(NULL, 0, (__bridge CFStringRef) text);
    CFStringNormalize(folded, kCFStringNormalizationFormC);
    CFStringFold(folded, kCFCompareCaseInsensitive | kCFCompareDiacriticInsensitive, locale);
    return CFBridgingRelease(folded);
}

BOOL FinderTypeSelectMatchesName(NSString *name, NSString *foldedPrefix, CFLocaleRef locale)
{
    NSUInteger length = foldedPrefix.length;
    if (name == nil || length == 0)
        return NO;
    NSString *foldedName = FinderTypeSelectFold(name, locale);
    if (!CFStringHasPrefix((__bridge CFStringRef) foldedName, (__bridge CFStringRef) foldedPrefix))
        return NO;
    // A UTF-16 prefix must end between code points.
    return length == foldedName.length
        || !CFStringIsSurrogateHighCharacter([foldedName characterAtIndex:length - 1])
        || !CFStringIsSurrogateLowCharacter([foldedName characterAtIndex:length]);
}
