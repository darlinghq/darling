//
//  NSBidiHelper.h
//  AppKit
//
//  Created by Airy ANDRE on 05/12/12.
//
//
#import <Foundation/Foundation.h>
#import <AppKit/NSParagraphStyle.h>

#ifdef __cplusplus
extern "C" {
#endif
// Whether the text has a character that can set a right-to-left direction. Text
// without one, in a paragraph that is not right-to-left itself, needs no bidi.
BOOL NSBidiHelperNeedsBidi(const unichar *text, NSUInteger length);

// The level of a paragraph with this text and base writing direction; a natural
// direction is that of the first strong character.
uint8_t NSBidiHelperBaseLevel(const unichar *text, NSUInteger length, NSWritingDirection direction);

// The embedding levels of the characters of a paragraph.
void NSBidiHelperParagraph(uint8_t baseLevel, const unichar *text, uint8_t *levels, NSUInteger length);

// Adjusts the levels of the whitespace of a line that starts with the text.
void NSBidiHelperResolveLine(uint8_t baseLevel, const unichar *text, uint8_t *levels, NSUInteger length);

// Reorders items in logical order into display order. The text, which can be
// NULL, keeps marks behind the character they belong to.
void NSBidiHelperReorder(NSUInteger *items, const unichar *text, const uint8_t *levels, NSUInteger length);

// Replaces the characters of right-to-left runs that have a mirror image.
void NSBidiHelperMirror(unichar *text, const uint8_t *levels, NSUInteger length);
#ifdef __cplusplus
}
#endif
