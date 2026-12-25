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

#import <WebKit/DOM.h>
#import "proxy/WKRDOM.h"

@implementation DOMCSSRule
GET_NUMBER(unsigned short, type, unsignedShortValue)
GET_OBJECT(NSString *, cssText)
SET_OBJECT(NSString *, setCssText)
GET_OBJECT(DOMCSSStyleSheet *, parentStyleSheet)
GET_OBJECT(DOMCSSRule *, parentRule)
@end

@implementation DOMCSSCharsetRule
GET_OBJECT(NSString *, encoding)
@end

@implementation DOMCSSFontFaceRule
GET_OBJECT(DOMCSSStyleDeclaration *, style)
@end

@implementation DOMCSSImportRule
GET_OBJECT(NSString *, href)
GET_OBJECT(DOMMediaList *, media)
GET_OBJECT(DOMCSSStyleSheet *, styleSheet)
@end

@implementation DOMCSSMediaRule
GET_OBJECT(DOMMediaList *, media)
GET_OBJECT(DOMCSSRuleList *, cssRules)
- (unsigned)insertRule:(NSString *)rule index:(unsigned)index
{
    return [WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, rule, NUM(index))) unsignedIntValue];
}
- (void)deleteRule:(unsigned)index
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, NUM(index)));
}
- (unsigned)insertRule:(NSString *)rule :(unsigned)index
{
    return [WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, rule, NUM(index))) unsignedIntValue];
}
@end

@implementation DOMCSSPageRule
GET_OBJECT(NSString *, selectorText)
SET_OBJECT(NSString *, setSelectorText)
GET_OBJECT(DOMCSSStyleDeclaration *, style)
@end

@implementation DOMCSSStyleRule
GET_OBJECT(NSString *, selectorText)
SET_OBJECT(NSString *, setSelectorText)
GET_OBJECT(DOMCSSStyleDeclaration *, style)
@end

@implementation DOMCSSUnknownRule
@end

@implementation DOMCSSRuleList
GET_NUMBER(unsigned, length, unsignedIntValue)
- (DOMCSSRule *)item:(unsigned)index
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, NUM(index)));
}
@end

@implementation DOMCSSStyleDeclaration
GET_OBJECT(NSString *, cssText)
SET_OBJECT(NSString *, setCssText)
GET_NUMBER(unsigned, length, unsignedIntValue)
GET_OBJECT(DOMCSSRule *, parentRule)
- (NSString *)getPropertyValue:(NSString *)propertyName
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, propertyName));
}
- (DOMCSSValue *)getPropertyCSSValue:(NSString *)propertyName
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, propertyName));
}
- (NSString *)removeProperty:(NSString *)propertyName
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, propertyName));
}
- (NSString *)getPropertyPriority:(NSString *)propertyName
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, propertyName));
}
- (void)setProperty:(NSString *)propertyName value:(NSString *)value priority:(NSString *)priority
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(3, propertyName, value, priority));
}
- (NSString *)item:(unsigned)index
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, NUM(index)));
}
- (NSString *)getPropertyShorthand:(NSString *)propertyName
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, propertyName));
}
- (BOOL)isPropertyImplicit:(NSString *)propertyName
{
    return [WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, propertyName)) boolValue];
}
- (void)setProperty:(NSString *)propertyName :(NSString *)value :(NSString *)priority
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(3, propertyName, value, priority));
}
GET_OBJECT(NSString *, azimuth)
SET_OBJECT(NSString *, setAzimuth)
GET_OBJECT(NSString *, background)
SET_OBJECT(NSString *, setBackground)
GET_OBJECT(NSString *, backgroundAttachment)
SET_OBJECT(NSString *, setBackgroundAttachment)
GET_OBJECT(NSString *, backgroundColor)
SET_OBJECT(NSString *, setBackgroundColor)
GET_OBJECT(NSString *, backgroundImage)
SET_OBJECT(NSString *, setBackgroundImage)
GET_OBJECT(NSString *, backgroundPosition)
SET_OBJECT(NSString *, setBackgroundPosition)
GET_OBJECT(NSString *, backgroundRepeat)
SET_OBJECT(NSString *, setBackgroundRepeat)
GET_OBJECT(NSString *, border)
SET_OBJECT(NSString *, setBorder)
GET_OBJECT(NSString *, borderCollapse)
SET_OBJECT(NSString *, setBorderCollapse)
GET_OBJECT(NSString *, borderColor)
SET_OBJECT(NSString *, setBorderColor)
GET_OBJECT(NSString *, borderSpacing)
SET_OBJECT(NSString *, setBorderSpacing)
GET_OBJECT(NSString *, borderStyle)
SET_OBJECT(NSString *, setBorderStyle)
GET_OBJECT(NSString *, borderTop)
SET_OBJECT(NSString *, setBorderTop)
GET_OBJECT(NSString *, borderRight)
SET_OBJECT(NSString *, setBorderRight)
GET_OBJECT(NSString *, borderBottom)
SET_OBJECT(NSString *, setBorderBottom)
GET_OBJECT(NSString *, borderLeft)
SET_OBJECT(NSString *, setBorderLeft)
GET_OBJECT(NSString *, borderTopColor)
SET_OBJECT(NSString *, setBorderTopColor)
GET_OBJECT(NSString *, borderRightColor)
SET_OBJECT(NSString *, setBorderRightColor)
GET_OBJECT(NSString *, borderBottomColor)
SET_OBJECT(NSString *, setBorderBottomColor)
GET_OBJECT(NSString *, borderLeftColor)
SET_OBJECT(NSString *, setBorderLeftColor)
GET_OBJECT(NSString *, borderTopStyle)
SET_OBJECT(NSString *, setBorderTopStyle)
GET_OBJECT(NSString *, borderRightStyle)
SET_OBJECT(NSString *, setBorderRightStyle)
GET_OBJECT(NSString *, borderBottomStyle)
SET_OBJECT(NSString *, setBorderBottomStyle)
GET_OBJECT(NSString *, borderLeftStyle)
SET_OBJECT(NSString *, setBorderLeftStyle)
GET_OBJECT(NSString *, borderTopWidth)
SET_OBJECT(NSString *, setBorderTopWidth)
GET_OBJECT(NSString *, borderRightWidth)
SET_OBJECT(NSString *, setBorderRightWidth)
GET_OBJECT(NSString *, borderBottomWidth)
SET_OBJECT(NSString *, setBorderBottomWidth)
GET_OBJECT(NSString *, borderLeftWidth)
SET_OBJECT(NSString *, setBorderLeftWidth)
GET_OBJECT(NSString *, borderWidth)
SET_OBJECT(NSString *, setBorderWidth)
GET_OBJECT(NSString *, bottom)
SET_OBJECT(NSString *, setBottom)
GET_OBJECT(NSString *, captionSide)
SET_OBJECT(NSString *, setCaptionSide)
GET_OBJECT(NSString *, clear)
SET_OBJECT(NSString *, setClear)
GET_OBJECT(NSString *, clip)
SET_OBJECT(NSString *, setClip)
GET_OBJECT(NSString *, color)
SET_OBJECT(NSString *, setColor)
GET_OBJECT(NSString *, content)
SET_OBJECT(NSString *, setContent)
GET_OBJECT(NSString *, counterIncrement)
SET_OBJECT(NSString *, setCounterIncrement)
GET_OBJECT(NSString *, counterReset)
SET_OBJECT(NSString *, setCounterReset)
GET_OBJECT(NSString *, cue)
SET_OBJECT(NSString *, setCue)
GET_OBJECT(NSString *, cueAfter)
SET_OBJECT(NSString *, setCueAfter)
GET_OBJECT(NSString *, cueBefore)
SET_OBJECT(NSString *, setCueBefore)
GET_OBJECT(NSString *, cursor)
SET_OBJECT(NSString *, setCursor)
GET_OBJECT(NSString *, direction)
SET_OBJECT(NSString *, setDirection)
GET_OBJECT(NSString *, display)
SET_OBJECT(NSString *, setDisplay)
GET_OBJECT(NSString *, elevation)
SET_OBJECT(NSString *, setElevation)
GET_OBJECT(NSString *, emptyCells)
SET_OBJECT(NSString *, setEmptyCells)
GET_OBJECT(NSString *, cssFloat)
SET_OBJECT(NSString *, setCssFloat)
GET_OBJECT(NSString *, font)
SET_OBJECT(NSString *, setFont)
GET_OBJECT(NSString *, fontFamily)
SET_OBJECT(NSString *, setFontFamily)
GET_OBJECT(NSString *, fontSize)
SET_OBJECT(NSString *, setFontSize)
GET_OBJECT(NSString *, fontSizeAdjust)
SET_OBJECT(NSString *, setFontSizeAdjust)
GET_OBJECT(NSString *, fontStretch)
SET_OBJECT(NSString *, setFontStretch)
GET_OBJECT(NSString *, fontStyle)
SET_OBJECT(NSString *, setFontStyle)
GET_OBJECT(NSString *, fontVariant)
SET_OBJECT(NSString *, setFontVariant)
GET_OBJECT(NSString *, fontWeight)
SET_OBJECT(NSString *, setFontWeight)
GET_OBJECT(NSString *, height)
SET_OBJECT(NSString *, setHeight)
GET_OBJECT(NSString *, left)
SET_OBJECT(NSString *, setLeft)
GET_OBJECT(NSString *, letterSpacing)
SET_OBJECT(NSString *, setLetterSpacing)
GET_OBJECT(NSString *, lineHeight)
SET_OBJECT(NSString *, setLineHeight)
GET_OBJECT(NSString *, listStyle)
SET_OBJECT(NSString *, setListStyle)
GET_OBJECT(NSString *, listStyleImage)
SET_OBJECT(NSString *, setListStyleImage)
GET_OBJECT(NSString *, listStylePosition)
SET_OBJECT(NSString *, setListStylePosition)
GET_OBJECT(NSString *, listStyleType)
SET_OBJECT(NSString *, setListStyleType)
GET_OBJECT(NSString *, margin)
SET_OBJECT(NSString *, setMargin)
GET_OBJECT(NSString *, marginTop)
SET_OBJECT(NSString *, setMarginTop)
GET_OBJECT(NSString *, marginRight)
SET_OBJECT(NSString *, setMarginRight)
GET_OBJECT(NSString *, marginBottom)
SET_OBJECT(NSString *, setMarginBottom)
GET_OBJECT(NSString *, marginLeft)
SET_OBJECT(NSString *, setMarginLeft)
GET_OBJECT(NSString *, markerOffset)
SET_OBJECT(NSString *, setMarkerOffset)
GET_OBJECT(NSString *, marks)
SET_OBJECT(NSString *, setMarks)
GET_OBJECT(NSString *, maxHeight)
SET_OBJECT(NSString *, setMaxHeight)
GET_OBJECT(NSString *, maxWidth)
SET_OBJECT(NSString *, setMaxWidth)
GET_OBJECT(NSString *, minHeight)
SET_OBJECT(NSString *, setMinHeight)
GET_OBJECT(NSString *, minWidth)
SET_OBJECT(NSString *, setMinWidth)
GET_OBJECT(NSString *, orphans)
SET_OBJECT(NSString *, setOrphans)
GET_OBJECT(NSString *, outline)
SET_OBJECT(NSString *, setOutline)
GET_OBJECT(NSString *, outlineColor)
SET_OBJECT(NSString *, setOutlineColor)
GET_OBJECT(NSString *, outlineStyle)
SET_OBJECT(NSString *, setOutlineStyle)
GET_OBJECT(NSString *, outlineWidth)
SET_OBJECT(NSString *, setOutlineWidth)
GET_OBJECT(NSString *, overflow)
SET_OBJECT(NSString *, setOverflow)
GET_OBJECT(NSString *, padding)
SET_OBJECT(NSString *, setPadding)
GET_OBJECT(NSString *, paddingTop)
SET_OBJECT(NSString *, setPaddingTop)
GET_OBJECT(NSString *, paddingRight)
SET_OBJECT(NSString *, setPaddingRight)
GET_OBJECT(NSString *, paddingBottom)
SET_OBJECT(NSString *, setPaddingBottom)
GET_OBJECT(NSString *, paddingLeft)
SET_OBJECT(NSString *, setPaddingLeft)
GET_OBJECT(NSString *, page)
SET_OBJECT(NSString *, setPage)
GET_OBJECT(NSString *, pageBreakAfter)
SET_OBJECT(NSString *, setPageBreakAfter)
GET_OBJECT(NSString *, pageBreakBefore)
SET_OBJECT(NSString *, setPageBreakBefore)
GET_OBJECT(NSString *, pageBreakInside)
SET_OBJECT(NSString *, setPageBreakInside)
GET_OBJECT(NSString *, pause)
SET_OBJECT(NSString *, setPause)
GET_OBJECT(NSString *, pauseAfter)
SET_OBJECT(NSString *, setPauseAfter)
GET_OBJECT(NSString *, pauseBefore)
SET_OBJECT(NSString *, setPauseBefore)
GET_OBJECT(NSString *, pitch)
SET_OBJECT(NSString *, setPitch)
GET_OBJECT(NSString *, pitchRange)
SET_OBJECT(NSString *, setPitchRange)
GET_OBJECT(NSString *, playDuring)
SET_OBJECT(NSString *, setPlayDuring)
GET_OBJECT(NSString *, position)
SET_OBJECT(NSString *, setPosition)
GET_OBJECT(NSString *, quotes)
SET_OBJECT(NSString *, setQuotes)
GET_OBJECT(NSString *, richness)
SET_OBJECT(NSString *, setRichness)
GET_OBJECT(NSString *, right)
SET_OBJECT(NSString *, setRight)
GET_OBJECT(NSString *, size)
SET_OBJECT(NSString *, setSize)
GET_OBJECT(NSString *, speak)
SET_OBJECT(NSString *, setSpeak)
GET_OBJECT(NSString *, speakHeader)
SET_OBJECT(NSString *, setSpeakHeader)
GET_OBJECT(NSString *, speakNumeral)
SET_OBJECT(NSString *, setSpeakNumeral)
GET_OBJECT(NSString *, speakPunctuation)
SET_OBJECT(NSString *, setSpeakPunctuation)
GET_OBJECT(NSString *, speechRate)
SET_OBJECT(NSString *, setSpeechRate)
GET_OBJECT(NSString *, stress)
SET_OBJECT(NSString *, setStress)
GET_OBJECT(NSString *, tableLayout)
SET_OBJECT(NSString *, setTableLayout)
GET_OBJECT(NSString *, textAlign)
SET_OBJECT(NSString *, setTextAlign)
GET_OBJECT(NSString *, textDecoration)
SET_OBJECT(NSString *, setTextDecoration)
GET_OBJECT(NSString *, textIndent)
SET_OBJECT(NSString *, setTextIndent)
GET_OBJECT(NSString *, textShadow)
SET_OBJECT(NSString *, setTextShadow)
GET_OBJECT(NSString *, textTransform)
SET_OBJECT(NSString *, setTextTransform)
GET_OBJECT(NSString *, top)
SET_OBJECT(NSString *, setTop)
GET_OBJECT(NSString *, unicodeBidi)
SET_OBJECT(NSString *, setUnicodeBidi)
GET_OBJECT(NSString *, verticalAlign)
SET_OBJECT(NSString *, setVerticalAlign)
GET_OBJECT(NSString *, visibility)
SET_OBJECT(NSString *, setVisibility)
GET_OBJECT(NSString *, voiceFamily)
SET_OBJECT(NSString *, setVoiceFamily)
GET_OBJECT(NSString *, volume)
SET_OBJECT(NSString *, setVolume)
GET_OBJECT(NSString *, whiteSpace)
SET_OBJECT(NSString *, setWhiteSpace)
GET_OBJECT(NSString *, widows)
SET_OBJECT(NSString *, setWidows)
GET_OBJECT(NSString *, width)
SET_OBJECT(NSString *, setWidth)
GET_OBJECT(NSString *, wordSpacing)
SET_OBJECT(NSString *, setWordSpacing)
GET_OBJECT(NSString *, zIndex)
SET_OBJECT(NSString *, setZIndex)
@end

@implementation DOMCSSStyleSheet
GET_OBJECT(DOMCSSRule *, ownerRule)
GET_OBJECT(DOMCSSRuleList *, cssRules)
GET_OBJECT(DOMCSSRuleList *, rules)
- (unsigned)insertRule:(NSString *)rule index:(unsigned)index
{
    return [WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, rule, NUM(index))) unsignedIntValue];
}
- (void)deleteRule:(unsigned)index
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, NUM(index)));
}
- (int)addRule:(NSString *)selector style:(NSString *)style index:(unsigned)index
{
    return [WKRDOMInvoke(self, _cmd, WKRDOMArguments(3, selector, style, NUM(index))) intValue];
}
- (void)removeRule:(unsigned)index
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, NUM(index)));
}
- (unsigned)insertRule:(NSString *)rule :(unsigned)index
{
    return [WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, rule, NUM(index))) unsignedIntValue];
}
@end

@implementation DOMCSSValue
GET_OBJECT(NSString *, cssText)
SET_OBJECT(NSString *, setCssText)
GET_NUMBER(unsigned short, cssValueType, unsignedShortValue)
@end

@implementation DOMCSSPrimitiveValue
GET_NUMBER(unsigned short, primitiveType, unsignedShortValue)
- (void)setFloatValue:(unsigned short)unitType floatValue:(float)floatValue
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, NUM(unitType), NUM(floatValue)));
}
- (float)getFloatValue:(unsigned short)unitType
{
    return [WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, NUM(unitType))) floatValue];
}
- (void)setStringValue:(unsigned short)stringType stringValue:(NSString *)stringValue
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, NUM(stringType), stringValue));
}
GET_OBJECT(NSString *, getStringValue)
GET_OBJECT(DOMCounter *, getCounterValue)
GET_OBJECT(DOMRect *, getRectValue)
GET_OBJECT(DOMRGBColor *, getRGBColorValue)
- (void)setFloatValue:(unsigned short)unitType :(float)floatValue
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, NUM(unitType), NUM(floatValue)));
}
- (void)setStringValue:(unsigned short)stringType :(NSString *)stringValue
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, NUM(stringType), stringValue));
}
@end

@implementation DOMCSSValueList
GET_NUMBER(unsigned, length, unsignedIntValue)
- (DOMCSSValue *)item:(unsigned)index
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, NUM(index)));
}
@end

@implementation DOMCounter
GET_OBJECT(NSString *, identifier)
GET_OBJECT(NSString *, listStyle)
GET_OBJECT(NSString *, separator)
@end

@implementation DOMRGBColor
GET_OBJECT(DOMCSSPrimitiveValue *, red)
GET_OBJECT(DOMCSSPrimitiveValue *, green)
GET_OBJECT(DOMCSSPrimitiveValue *, blue)
GET_OBJECT(DOMCSSPrimitiveValue *, alpha)
GET_OBJECT(NSColor *, color)
@end

@implementation DOMRect
GET_OBJECT(DOMCSSPrimitiveValue *, top)
GET_OBJECT(DOMCSSPrimitiveValue *, right)
GET_OBJECT(DOMCSSPrimitiveValue *, bottom)
GET_OBJECT(DOMCSSPrimitiveValue *, left)
@end
