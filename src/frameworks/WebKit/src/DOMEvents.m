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

NSString * const DOMEventException = @"DOMEventException";

@implementation DOMEvent
GET_OBJECT(NSString *, type)
GET_OBJECT(id <DOMEventTarget>, target)
GET_OBJECT(id <DOMEventTarget>, currentTarget)
GET_NUMBER(unsigned short, eventPhase, unsignedShortValue)
GET_NUMBER(BOOL, bubbles, boolValue)
GET_NUMBER(BOOL, cancelable, boolValue)
GET_NUMBER(DOMTimeStamp, timeStamp, unsignedLongLongValue)
GET_OBJECT(id <DOMEventTarget>, srcElement)
GET_NUMBER(BOOL, returnValue, boolValue)
SET_NUMBER(BOOL, setReturnValue)
GET_NUMBER(BOOL, cancelBubble, boolValue)
SET_NUMBER(BOOL, setCancelBubble)
- (void)stopPropagation
{
    WKRDOMInvoke(self, _cmd, nil);
}
- (void)preventDefault
{
    WKRDOMInvoke(self, _cmd, nil);
}
- (void)initEvent:(NSString *)eventTypeArg canBubbleArg:(BOOL)canBubbleArg cancelableArg:(BOOL)cancelableArg
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(3, eventTypeArg, NUM(canBubbleArg), NUM(cancelableArg)));
}
- (void)initEvent:(NSString *)eventTypeArg :(BOOL)canBubbleArg :(BOOL)cancelableArg
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(3, eventTypeArg, NUM(canBubbleArg), NUM(cancelableArg)));
}
@end

@implementation DOMUIEvent
GET_OBJECT(DOMAbstractView *, view)
GET_NUMBER(int, detail, intValue)
GET_NUMBER(int, keyCode, intValue)
GET_NUMBER(int, charCode, intValue)
GET_NUMBER(int, layerX, intValue)
GET_NUMBER(int, layerY, intValue)
GET_NUMBER(int, pageX, intValue)
GET_NUMBER(int, pageY, intValue)
GET_NUMBER(int, which, intValue)
- (void)initUIEvent:(NSString *)type canBubble:(BOOL)canBubble cancelable:(BOOL)cancelable view:(DOMAbstractView *)view detail:(int)detail
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(5, type, NUM(canBubble), NUM(cancelable), view, NUM(detail)));
}
- (void)initUIEvent:(NSString *)type :(BOOL)canBubble :(BOOL)cancelable :(DOMAbstractView *)view :(int)detail
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(5, type, NUM(canBubble), NUM(cancelable), view, NUM(detail)));
}
@end

@implementation DOMKeyboardEvent
GET_OBJECT(NSString *, keyIdentifier)
GET_NUMBER(unsigned, location, unsignedIntValue)
GET_NUMBER(unsigned, keyLocation, unsignedIntValue)
GET_NUMBER(BOOL, ctrlKey, boolValue)
GET_NUMBER(BOOL, shiftKey, boolValue)
GET_NUMBER(BOOL, altKey, boolValue)
GET_NUMBER(BOOL, metaKey, boolValue)
GET_NUMBER(BOOL, altGraphKey, boolValue)
GET_NUMBER(int, keyCode, intValue)
GET_NUMBER(int, charCode, intValue)
- (BOOL)getModifierState:(NSString *)keyIdentifierArg
{
    return [WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, keyIdentifierArg)) boolValue];
}
- (void)initKeyboardEvent:(NSString *)type canBubble:(BOOL)canBubble cancelable:(BOOL)cancelable view:(DOMAbstractView *)view keyIdentifier:(NSString *)keyIdentifier location:(unsigned)location ctrlKey:(BOOL)ctrlKey altKey:(BOOL)altKey shiftKey:(BOOL)shiftKey metaKey:(BOOL)metaKey altGraphKey:(BOOL)altGraphKey
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(11, type, NUM(canBubble), NUM(cancelable), view, keyIdentifier, NUM(location), NUM(ctrlKey), NUM(altKey), NUM(shiftKey), NUM(metaKey), NUM(altGraphKey)));
}
- (void)initKeyboardEvent:(NSString *)type canBubble:(BOOL)canBubble cancelable:(BOOL)cancelable view:(DOMAbstractView *)view keyIdentifier:(NSString *)keyIdentifier location:(unsigned)location ctrlKey:(BOOL)ctrlKey altKey:(BOOL)altKey shiftKey:(BOOL)shiftKey metaKey:(BOOL)metaKey
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(10, type, NUM(canBubble), NUM(cancelable), view, keyIdentifier, NUM(location), NUM(ctrlKey), NUM(altKey), NUM(shiftKey), NUM(metaKey)));
}
- (void)initKeyboardEvent:(NSString *)type canBubble:(BOOL)canBubble cancelable:(BOOL)cancelable view:(DOMAbstractView *)view keyIdentifier:(NSString *)keyIdentifier keyLocation:(unsigned)keyLocation ctrlKey:(BOOL)ctrlKey altKey:(BOOL)altKey shiftKey:(BOOL)shiftKey metaKey:(BOOL)metaKey altGraphKey:(BOOL)altGraphKey
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(11, type, NUM(canBubble), NUM(cancelable), view, keyIdentifier, NUM(keyLocation), NUM(ctrlKey), NUM(altKey), NUM(shiftKey), NUM(metaKey), NUM(altGraphKey)));
}
- (void)initKeyboardEvent:(NSString *)type canBubble:(BOOL)canBubble cancelable:(BOOL)cancelable view:(DOMAbstractView *)view keyIdentifier:(NSString *)keyIdentifier keyLocation:(unsigned)keyLocation ctrlKey:(BOOL)ctrlKey altKey:(BOOL)altKey shiftKey:(BOOL)shiftKey metaKey:(BOOL)metaKey
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(10, type, NUM(canBubble), NUM(cancelable), view, keyIdentifier, NUM(keyLocation), NUM(ctrlKey), NUM(altKey), NUM(shiftKey), NUM(metaKey)));
}
@end

@implementation DOMMouseEvent
GET_NUMBER(int, screenX, intValue)
GET_NUMBER(int, screenY, intValue)
GET_NUMBER(int, clientX, intValue)
GET_NUMBER(int, clientY, intValue)
GET_NUMBER(BOOL, ctrlKey, boolValue)
GET_NUMBER(BOOL, shiftKey, boolValue)
GET_NUMBER(BOOL, altKey, boolValue)
GET_NUMBER(BOOL, metaKey, boolValue)
GET_NUMBER(short, button, shortValue)
GET_OBJECT(id <DOMEventTarget>, relatedTarget)
GET_NUMBER(int, offsetX, intValue)
GET_NUMBER(int, offsetY, intValue)
GET_NUMBER(int, x, intValue)
GET_NUMBER(int, y, intValue)
GET_OBJECT(DOMNode *, fromElement)
GET_OBJECT(DOMNode *, toElement)
- (void)initMouseEvent:(NSString *)type canBubble:(BOOL)canBubble cancelable:(BOOL)cancelable view:(DOMAbstractView *)view detail:(int)detail screenX:(int)screenX screenY:(int)screenY clientX:(int)clientX clientY:(int)clientY ctrlKey:(BOOL)ctrlKey altKey:(BOOL)altKey shiftKey:(BOOL)shiftKey metaKey:(BOOL)metaKey button:(unsigned short)button relatedTarget:(id <DOMEventTarget>)relatedTarget
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(15, type, NUM(canBubble), NUM(cancelable), view, NUM(detail), NUM(screenX), NUM(screenY), NUM(clientX), NUM(clientY), NUM(ctrlKey), NUM(altKey), NUM(shiftKey), NUM(metaKey), NUM(button), relatedTarget));
}
- (void)initMouseEvent:(NSString *)type :(BOOL)canBubble :(BOOL)cancelable :(DOMAbstractView *)view :(int)detail :(int)screenX :(int)screenY :(int)clientX :(int)clientY :(BOOL)ctrlKey :(BOOL)altKey :(BOOL)shiftKey :(BOOL)metaKey :(unsigned short)button :(id <DOMEventTarget>)relatedTarget
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(15, type, NUM(canBubble), NUM(cancelable), view, NUM(detail), NUM(screenX), NUM(screenY), NUM(clientX), NUM(clientY), NUM(ctrlKey), NUM(altKey), NUM(shiftKey), NUM(metaKey), NUM(button), relatedTarget));
}
@end

@implementation DOMMutationEvent
GET_OBJECT(DOMNode *, relatedNode)
GET_OBJECT(NSString *, prevValue)
GET_OBJECT(NSString *, newValue)
GET_OBJECT(NSString *, attrName)
GET_NUMBER(unsigned short, attrChange, unsignedShortValue)
- (void)initMutationEvent:(NSString *)type canBubble:(BOOL)canBubble cancelable:(BOOL)cancelable relatedNode:(DOMNode *)relatedNode prevValue:(NSString *)prevValue newValue:(NSString *)newValue attrName:(NSString *)attrName attrChange:(unsigned short)attrChange
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(8, type, NUM(canBubble), NUM(cancelable), relatedNode, prevValue, newValue, attrName, NUM(attrChange)));
}
- (void)initMutationEvent:(NSString *)type :(BOOL)canBubble :(BOOL)cancelable :(DOMNode *)relatedNode :(NSString *)prevValue :(NSString *)newValue :(NSString *)attrName :(unsigned short)attrChange
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(8, type, NUM(canBubble), NUM(cancelable), relatedNode, prevValue, newValue, attrName, NUM(attrChange)));
}
@end

@implementation DOMOverflowEvent
GET_NUMBER(unsigned short, orient, unsignedShortValue)
GET_NUMBER(BOOL, horizontalOverflow, boolValue)
GET_NUMBER(BOOL, verticalOverflow, boolValue)
- (void)initOverflowEvent:(unsigned short)orient horizontalOverflow:(BOOL)horizontalOverflow verticalOverflow:(BOOL)verticalOverflow
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(3, NUM(orient), NUM(horizontalOverflow), NUM(verticalOverflow)));
}
@end

@implementation DOMProgressEvent
GET_NUMBER(BOOL, lengthComputable, boolValue)
GET_NUMBER(unsigned long long, loaded, unsignedLongLongValue)
GET_NUMBER(unsigned long long, total, unsignedLongLongValue)
@end

@implementation DOMWheelEvent
GET_NUMBER(int, wheelDeltaX, intValue)
GET_NUMBER(int, wheelDeltaY, intValue)
GET_NUMBER(int, wheelDelta, intValue)
GET_NUMBER(BOOL, isHorizontal, boolValue)
- (void)initWheelEvent:(int)wheelDeltaX wheelDeltaY:(int)wheelDeltaY view:(DOMAbstractView *)view screenX:(int)screenX screenY:(int)screenY clientX:(int)clientX clientY:(int)clientY ctrlKey:(BOOL)ctrlKey altKey:(BOOL)altKey shiftKey:(BOOL)shiftKey metaKey:(BOOL)metaKey
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(11, NUM(wheelDeltaX), NUM(wheelDeltaY), view, NUM(screenX), NUM(screenY), NUM(clientX), NUM(clientY), NUM(ctrlKey), NUM(altKey), NUM(shiftKey), NUM(metaKey)));
}
@end
