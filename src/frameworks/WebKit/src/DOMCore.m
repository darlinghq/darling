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

NSString * const DOMException = @"DOMException";

@implementation DOMObject

// A DOM object stands for one object of the document, also as a key
- (id)copyWithZone:(NSZone *)zone
{
    return [self retain];
}

GET_OBJECT(DOMStyleSheet *, sheet)
@end

@implementation DOMNode
GET_OBJECT(NSString *, nodeName)
GET_OBJECT(NSString *, nodeValue)
SET_OBJECT(NSString *, setNodeValue)
GET_NUMBER(unsigned short, nodeType, unsignedShortValue)
GET_OBJECT(DOMNode *, parentNode)
GET_OBJECT(DOMNodeList *, childNodes)
GET_OBJECT(DOMNode *, firstChild)
GET_OBJECT(DOMNode *, lastChild)
GET_OBJECT(DOMNode *, previousSibling)
GET_OBJECT(DOMNode *, nextSibling)
GET_OBJECT(DOMDocument *, ownerDocument)
GET_OBJECT(NSString *, namespaceURI)
GET_OBJECT(NSString *, prefix)
SET_OBJECT(NSString *, setPrefix)
GET_OBJECT(NSString *, localName)
GET_OBJECT(DOMNamedNodeMap *, attributes)
GET_OBJECT(NSString *, baseURI)
GET_OBJECT(NSString *, textContent)
SET_OBJECT(NSString *, setTextContent)
GET_OBJECT(DOMElement *, parentElement)
GET_NUMBER(BOOL, isContentEditable, boolValue)
- (DOMNode *)insertBefore:(DOMNode *)newChild refChild:(DOMNode *)refChild
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, newChild, refChild));
}
- (DOMNode *)replaceChild:(DOMNode *)newChild oldChild:(DOMNode *)oldChild
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, newChild, oldChild));
}
- (DOMNode *)removeChild:(DOMNode *)oldChild
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, oldChild));
}
- (DOMNode *)appendChild:(DOMNode *)newChild
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, newChild));
}
GET_NUMBER(BOOL, hasChildNodes, boolValue)
- (DOMNode *)cloneNode:(BOOL)deep
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, NUM(deep)));
}
- (void)normalize
{
    WKRDOMInvoke(self, _cmd, nil);
}
- (BOOL)isSupported:(NSString *)feature version:(NSString *)version
{
    return [WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, feature, version)) boolValue];
}
GET_NUMBER(BOOL, hasAttributes, boolValue)
- (BOOL)isSameNode:(DOMNode *)other
{
    return [WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, other)) boolValue];
}
- (BOOL)isEqualNode:(DOMNode *)other
{
    return [WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, other)) boolValue];
}
- (NSString *)lookupPrefix:(NSString *)namespaceURI
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, namespaceURI));
}
- (NSString *)lookupNamespaceURI:(NSString *)prefix
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, prefix));
}
- (BOOL)isDefaultNamespace:(NSString *)namespaceURI
{
    return [WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, namespaceURI)) boolValue];
}
- (unsigned short)compareDocumentPosition:(DOMNode *)other
{
    return [WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, other)) unsignedShortValue];
}
- (BOOL)contains:(DOMNode *)other
{
    return [WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, other)) boolValue];
}
- (DOMNode *)insertBefore:(DOMNode *)newChild :(DOMNode *)refChild
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, newChild, refChild));
}
- (DOMNode *)replaceChild:(DOMNode *)newChild :(DOMNode *)oldChild
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, newChild, oldChild));
}
- (BOOL)isSupported:(NSString *)feature :(NSString *)version
{
    return [WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, feature, version)) boolValue];
}
- (NSRect)boundingBox
{
    return WKRDOMRect(WKRDOMInvoke(self, _cmd, nil));
}
GET_OBJECT(NSArray *, lineBoxRects)
GET_OBJECT(WebArchive *, webArchive)
- (void)addEventListener:(NSString *)type listener:(id <DOMEventListener>)listener useCapture:(BOOL)useCapture
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(3, type, listener, NUM(useCapture)));
}
- (void)removeEventListener:(NSString *)type listener:(id <DOMEventListener>)listener useCapture:(BOOL)useCapture
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(3, type, listener, NUM(useCapture)));
}
- (BOOL)dispatchEvent:(DOMEvent *)event
{
    return [WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, event)) boolValue];
}
- (void)addEventListener:(NSString *)type :(id <DOMEventListener>)listener :(BOOL)useCapture
{
    [self addEventListener:type listener:listener useCapture:useCapture];
}
- (void)removeEventListener:(NSString *)type :(id <DOMEventListener>)listener :(BOOL)useCapture
{
    [self removeEventListener:type listener:listener useCapture:useCapture];
}
@end

@implementation DOMAttr
GET_OBJECT(NSString *, name)
GET_NUMBER(BOOL, specified, boolValue)
GET_OBJECT(NSString *, value)
SET_OBJECT(NSString *, setValue)
GET_OBJECT(DOMElement *, ownerElement)
GET_OBJECT(DOMCSSStyleDeclaration *, style)
@end

@implementation DOMCharacterData
GET_OBJECT(NSString *, data)
SET_OBJECT(NSString *, setData)
GET_NUMBER(unsigned, length, unsignedIntValue)
- (NSString *)substringData:(unsigned)offset length:(unsigned)length
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, NUM(offset), NUM(length)));
}
- (void)appendData:(NSString *)data
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, data));
}
- (void)insertData:(unsigned)offset data:(NSString *)data
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, NUM(offset), data));
}
- (void)deleteData:(unsigned)offset length:(unsigned)length
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, NUM(offset), NUM(length)));
}
- (void)replaceData:(unsigned)offset length:(unsigned)length data:(NSString *)data
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(3, NUM(offset), NUM(length), data));
}
- (NSString *)substringData:(unsigned)offset :(unsigned)length
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, NUM(offset), NUM(length)));
}
- (void)insertData:(unsigned)offset :(NSString *)data
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, NUM(offset), data));
}
- (void)deleteData:(unsigned)offset :(unsigned)length
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, NUM(offset), NUM(length)));
}
- (void)replaceData:(unsigned)offset :(unsigned)length :(NSString *)data
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(3, NUM(offset), NUM(length), data));
}
@end

@implementation DOMText
GET_OBJECT(NSString *, wholeText)
- (DOMText *)splitText:(unsigned)offset
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, NUM(offset)));
}
- (DOMText *)replaceWholeText:(NSString *)content
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, content));
}
@end

@implementation DOMCDATASection
@end

@implementation DOMComment
@end

@implementation DOMDocument
GET_OBJECT(DOMDocumentType *, doctype)
GET_OBJECT(DOMImplementation *, implementation)
GET_OBJECT(DOMElement *, documentElement)
GET_OBJECT(NSString *, inputEncoding)
GET_OBJECT(NSString *, xmlEncoding)
GET_OBJECT(NSString *, xmlVersion)
SET_OBJECT(NSString *, setXmlVersion)
GET_NUMBER(BOOL, xmlStandalone, boolValue)
SET_NUMBER(BOOL, setXmlStandalone)
GET_OBJECT(NSString *, documentURI)
SET_OBJECT(NSString *, setDocumentURI)
GET_OBJECT(DOMAbstractView *, defaultView)
GET_OBJECT(DOMStyleSheetList *, styleSheets)
GET_OBJECT(NSString *, title)
SET_OBJECT(NSString *, setTitle)
GET_OBJECT(NSString *, referrer)
GET_OBJECT(NSString *, domain)
GET_OBJECT(NSString *, URL)
GET_OBJECT(NSString *, cookie)
SET_OBJECT(NSString *, setCookie)
GET_OBJECT(DOMHTMLElement *, body)
SET_OBJECT(DOMHTMLElement *, setBody)
GET_OBJECT(DOMHTMLCollection *, images)
GET_OBJECT(DOMHTMLCollection *, applets)
GET_OBJECT(DOMHTMLCollection *, links)
GET_OBJECT(DOMHTMLCollection *, forms)
GET_OBJECT(DOMHTMLCollection *, anchors)
GET_OBJECT(NSString *, lastModified)
GET_OBJECT(NSString *, charset)
SET_OBJECT(NSString *, setCharset)
GET_OBJECT(NSString *, defaultCharset)
GET_OBJECT(NSString *, readyState)
GET_OBJECT(NSString *, characterSet)
GET_OBJECT(NSString *, preferredStylesheetSet)
GET_OBJECT(NSString *, selectedStylesheetSet)
SET_OBJECT(NSString *, setSelectedStylesheetSet)
GET_OBJECT(DOMElement *, activeElement)
- (DOMElement *)createElement:(NSString *)tagName
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, tagName));
}
GET_OBJECT(DOMDocumentFragment *, createDocumentFragment)
- (DOMText *)createTextNode:(NSString *)data
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, data));
}
- (DOMComment *)createComment:(NSString *)data
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, data));
}
- (DOMCDATASection *)createCDATASection:(NSString *)data
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, data));
}
- (DOMProcessingInstruction *)createProcessingInstruction:(NSString *)target data:(NSString *)data
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, target, data));
}
- (DOMAttr *)createAttribute:(NSString *)name
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, name));
}
- (DOMEntityReference *)createEntityReference:(NSString *)name
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, name));
}
- (DOMNodeList *)getElementsByTagName:(NSString *)tagname
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, tagname));
}
- (DOMNode *)importNode:(DOMNode *)importedNode deep:(BOOL)deep
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, importedNode, NUM(deep)));
}
- (DOMElement *)createElementNS:(NSString *)namespaceURI qualifiedName:(NSString *)qualifiedName
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, namespaceURI, qualifiedName));
}
- (DOMAttr *)createAttributeNS:(NSString *)namespaceURI qualifiedName:(NSString *)qualifiedName
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, namespaceURI, qualifiedName));
}
- (DOMNodeList *)getElementsByTagNameNS:(NSString *)namespaceURI localName:(NSString *)localName
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, namespaceURI, localName));
}
- (DOMNode *)adoptNode:(DOMNode *)source
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, source));
}
- (DOMEvent *)createEvent:(NSString *)eventType
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, eventType));
}
GET_OBJECT(DOMRange *, createRange)
- (DOMNodeIterator *)createNodeIterator:(DOMNode *)root whatToShow:(unsigned)whatToShow filter:(id <DOMNodeFilter>)filter expandEntityReferences:(BOOL)expandEntityReferences
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(4, root, NUM(whatToShow), filter, NUM(expandEntityReferences)));
}
- (DOMTreeWalker *)createTreeWalker:(DOMNode *)root whatToShow:(unsigned)whatToShow filter:(id <DOMNodeFilter>)filter expandEntityReferences:(BOOL)expandEntityReferences
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(4, root, NUM(whatToShow), filter, NUM(expandEntityReferences)));
}
- (DOMCSSStyleDeclaration *)getOverrideStyle:(DOMElement *)element pseudoElement:(NSString *)pseudoElement
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, element, pseudoElement));
}
- (DOMXPathExpression *)createExpression:(NSString *)expression resolver:(id <DOMXPathNSResolver>)resolver
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, expression, resolver));
}
- (id <DOMXPathNSResolver>)createNSResolver:(DOMNode *)nodeResolver
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, nodeResolver));
}
- (DOMXPathResult *)evaluate:(NSString *)expression contextNode:(DOMNode *)contextNode resolver:(id <DOMXPathNSResolver>)resolver type:(unsigned short)type inResult:(DOMXPathResult *)inResult
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(5, expression, contextNode, resolver, NUM(type), inResult));
}
- (BOOL)execCommand:(NSString *)command userInterface:(BOOL)userInterface value:(NSString *)value
{
    return [WKRDOMInvoke(self, _cmd, WKRDOMArguments(3, command, NUM(userInterface), value)) boolValue];
}
- (BOOL)execCommand:(NSString *)command userInterface:(BOOL)userInterface
{
    return [WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, command, NUM(userInterface))) boolValue];
}
- (BOOL)execCommand:(NSString *)command
{
    return [WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, command)) boolValue];
}
- (BOOL)queryCommandEnabled:(NSString *)command
{
    return [WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, command)) boolValue];
}
- (BOOL)queryCommandIndeterm:(NSString *)command
{
    return [WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, command)) boolValue];
}
- (BOOL)queryCommandState:(NSString *)command
{
    return [WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, command)) boolValue];
}
- (BOOL)queryCommandSupported:(NSString *)command
{
    return [WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, command)) boolValue];
}
- (NSString *)queryCommandValue:(NSString *)command
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, command));
}
- (DOMNodeList *)getElementsByName:(NSString *)elementName
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, elementName));
}
- (DOMElement *)elementFromPoint:(int)x y:(int)y
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, NUM(x), NUM(y)));
}
GET_OBJECT(DOMCSSStyleDeclaration *, createCSSStyleDeclaration)
- (DOMCSSStyleDeclaration *)getComputedStyle:(DOMElement *)element pseudoElement:(NSString *)pseudoElement
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, element, pseudoElement));
}
- (DOMCSSRuleList *)getMatchedCSSRules:(DOMElement *)element pseudoElement:(NSString *)pseudoElement
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, element, pseudoElement));
}
- (DOMCSSRuleList *)getMatchedCSSRules:(DOMElement *)element pseudoElement:(NSString *)pseudoElement authorOnly:(BOOL)authorOnly
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(3, element, pseudoElement, NUM(authorOnly)));
}
- (DOMNodeList *)getElementsByClassName:(NSString *)classNames
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, classNames));
}
GET_NUMBER(BOOL, hasFocus, boolValue)
- (void)webkitCancelFullScreen
{
    WKRDOMInvoke(self, _cmd, nil);
}
- (DOMElement *)getElementById:(NSString *)elementId
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, elementId));
}
- (DOMElement *)querySelector:(NSString *)selectors
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, selectors));
}
- (DOMNodeList *)querySelectorAll:(NSString *)selectors
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, selectors));
}
- (DOMProcessingInstruction *)createProcessingInstruction:(NSString *)target :(NSString *)data
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, target, data));
}
- (DOMNode *)importNode:(DOMNode *)importedNode :(BOOL)deep
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, importedNode, NUM(deep)));
}
- (DOMElement *)createElementNS:(NSString *)namespaceURI :(NSString *)qualifiedName
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, namespaceURI, qualifiedName));
}
- (DOMAttr *)createAttributeNS:(NSString *)namespaceURI :(NSString *)qualifiedName
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, namespaceURI, qualifiedName));
}
- (DOMNodeList *)getElementsByTagNameNS:(NSString *)namespaceURI :(NSString *)localName
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, namespaceURI, localName));
}
- (DOMNodeIterator *)createNodeIterator:(DOMNode *)root :(unsigned)whatToShow :(id <DOMNodeFilter>)filter :(BOOL)expandEntityReferences
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(4, root, NUM(whatToShow), filter, NUM(expandEntityReferences)));
}
- (DOMTreeWalker *)createTreeWalker:(DOMNode *)root :(unsigned)whatToShow :(id <DOMNodeFilter>)filter :(BOOL)expandEntityReferences
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(4, root, NUM(whatToShow), filter, NUM(expandEntityReferences)));
}
- (DOMCSSStyleDeclaration *)getOverrideStyle:(DOMElement *)element :(NSString *)pseudoElement
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, element, pseudoElement));
}
- (DOMXPathExpression *)createExpression:(NSString *)expression :(id <DOMXPathNSResolver>)resolver
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, expression, resolver));
}
- (DOMXPathResult *)evaluate:(NSString *)expression :(DOMNode *)contextNode :(id <DOMXPathNSResolver>)resolver :(unsigned short)type :(DOMXPathResult *)inResult
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(5, expression, contextNode, resolver, NUM(type), inResult));
}
- (DOMCSSStyleDeclaration *)getComputedStyle:(DOMElement *)element :(NSString *)pseudoElement
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, element, pseudoElement));
}
GET_OBJECT(WebFrame *, webFrame)
- (NSURL *)URLWithAttributeString:(NSString *)string
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, string));
}
@end

@implementation DOMDocumentFragment
@end

@implementation DOMDocumentType
GET_OBJECT(NSString *, name)
GET_OBJECT(DOMNamedNodeMap *, entities)
GET_OBJECT(DOMNamedNodeMap *, notations)
GET_OBJECT(NSString *, publicId)
GET_OBJECT(NSString *, systemId)
GET_OBJECT(NSString *, internalSubset)
@end

@implementation DOMElement
GET_OBJECT(NSString *, tagName)
GET_OBJECT(DOMCSSStyleDeclaration *, style)
GET_NUMBER(int, offsetLeft, intValue)
GET_NUMBER(int, offsetTop, intValue)
GET_NUMBER(int, offsetWidth, intValue)
GET_NUMBER(int, offsetHeight, intValue)
GET_NUMBER(int, clientLeft, intValue)
GET_NUMBER(int, clientTop, intValue)
GET_NUMBER(int, clientWidth, intValue)
GET_NUMBER(int, clientHeight, intValue)
GET_NUMBER(int, scrollLeft, intValue)
SET_NUMBER(int, setScrollLeft)
GET_NUMBER(int, scrollTop, intValue)
SET_NUMBER(int, setScrollTop)
GET_NUMBER(int, scrollWidth, intValue)
GET_NUMBER(int, scrollHeight, intValue)
GET_OBJECT(DOMElement *, offsetParent)
GET_OBJECT(NSString *, innerHTML)
SET_OBJECT(NSString *, setInnerHTML)
GET_OBJECT(NSString *, outerHTML)
SET_OBJECT(NSString *, setOuterHTML)
GET_OBJECT(NSString *, className)
SET_OBJECT(NSString *, setClassName)
GET_OBJECT(NSString *, innerText)
GET_OBJECT(DOMElement *, previousElementSibling)
GET_OBJECT(DOMElement *, nextElementSibling)
GET_OBJECT(DOMElement *, firstElementChild)
GET_OBJECT(DOMElement *, lastElementChild)
GET_NUMBER(unsigned, childElementCount, unsignedIntValue)
- (NSString *)getAttribute:(NSString *)name
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, name));
}
- (void)setAttribute:(NSString *)name value:(NSString *)value
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, name, value));
}
- (void)removeAttribute:(NSString *)name
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, name));
}
- (DOMAttr *)getAttributeNode:(NSString *)name
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, name));
}
- (DOMAttr *)setAttributeNode:(DOMAttr *)newAttr
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, newAttr));
}
- (DOMAttr *)removeAttributeNode:(DOMAttr *)oldAttr
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, oldAttr));
}
- (DOMNodeList *)getElementsByTagName:(NSString *)name
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, name));
}
- (NSString *)getAttributeNS:(NSString *)namespaceURI localName:(NSString *)localName
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, namespaceURI, localName));
}
- (void)setAttributeNS:(NSString *)namespaceURI qualifiedName:(NSString *)qualifiedName value:(NSString *)value
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(3, namespaceURI, qualifiedName, value));
}
- (void)removeAttributeNS:(NSString *)namespaceURI localName:(NSString *)localName
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, namespaceURI, localName));
}
- (DOMNodeList *)getElementsByTagNameNS:(NSString *)namespaceURI localName:(NSString *)localName
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, namespaceURI, localName));
}
- (DOMAttr *)getAttributeNodeNS:(NSString *)namespaceURI localName:(NSString *)localName
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, namespaceURI, localName));
}
- (DOMAttr *)setAttributeNodeNS:(DOMAttr *)newAttr
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, newAttr));
}
- (BOOL)hasAttribute:(NSString *)name
{
    return [WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, name)) boolValue];
}
- (BOOL)hasAttributeNS:(NSString *)namespaceURI localName:(NSString *)localName
{
    return [WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, namespaceURI, localName)) boolValue];
}
- (void)focus
{
    WKRDOMInvoke(self, _cmd, nil);
}
- (void)blur
{
    WKRDOMInvoke(self, _cmd, nil);
}
- (void)scrollIntoView:(BOOL)alignWithTop
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, NUM(alignWithTop)));
}
- (void)scrollIntoViewIfNeeded:(BOOL)centerIfNeeded
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, NUM(centerIfNeeded)));
}
- (DOMNodeList *)getElementsByClassName:(NSString *)name
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, name));
}
- (void)webkitRequestFullScreen:(unsigned short)flags
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, NUM(flags)));
}
- (DOMElement *)querySelector:(NSString *)selectors
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, selectors));
}
- (DOMNodeList *)querySelectorAll:(NSString *)selectors
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, selectors));
}
- (void)setAttribute:(NSString *)name :(NSString *)value
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, name, value));
}
- (NSString *)getAttributeNS:(NSString *)namespaceURI :(NSString *)localName
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, namespaceURI, localName));
}
- (void)setAttributeNS:(NSString *)namespaceURI :(NSString *)qualifiedName :(NSString *)value
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(3, namespaceURI, qualifiedName, value));
}
- (void)removeAttributeNS:(NSString *)namespaceURI :(NSString *)localName
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, namespaceURI, localName));
}
- (DOMNodeList *)getElementsByTagNameNS:(NSString *)namespaceURI :(NSString *)localName
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, namespaceURI, localName));
}
- (DOMAttr *)getAttributeNodeNS:(NSString *)namespaceURI :(NSString *)localName
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, namespaceURI, localName));
}
- (BOOL)hasAttributeNS:(NSString *)namespaceURI :(NSString *)localName
{
    return [WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, namespaceURI, localName)) boolValue];
}
- (void)scrollByLines:(int)lines
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, NUM(lines)));
}
- (void)scrollByPages:(int)pages
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, NUM(pages)));
}
GET_OBJECT(NSImage *, image)
@end

@implementation DOMEntity
GET_OBJECT(NSString *, publicId)
GET_OBJECT(NSString *, systemId)
GET_OBJECT(NSString *, notationName)
@end

@implementation DOMEntityReference
@end

@implementation DOMImplementation
- (BOOL)hasFeature:(NSString *)feature version:(NSString *)version
{
    return [WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, feature, version)) boolValue];
}
- (DOMDocumentType *)createDocumentType:(NSString *)qualifiedName publicId:(NSString *)publicId systemId:(NSString *)systemId
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(3, qualifiedName, publicId, systemId));
}
- (DOMDocument *)createDocument:(NSString *)namespaceURI qualifiedName:(NSString *)qualifiedName doctype:(DOMDocumentType *)doctype
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(3, namespaceURI, qualifiedName, doctype));
}
- (DOMCSSStyleSheet *)createCSSStyleSheet:(NSString *)title media:(NSString *)media
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, title, media));
}
- (DOMHTMLDocument *)createHTMLDocument:(NSString *)title
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, title));
}
- (BOOL)hasFeature:(NSString *)feature :(NSString *)version
{
    return [WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, feature, version)) boolValue];
}
- (DOMDocumentType *)createDocumentType:(NSString *)qualifiedName :(NSString *)publicId :(NSString *)systemId
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(3, qualifiedName, publicId, systemId));
}
- (DOMDocument *)createDocument:(NSString *)namespaceURI :(NSString *)qualifiedName :(DOMDocumentType *)doctype
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(3, namespaceURI, qualifiedName, doctype));
}
- (DOMCSSStyleSheet *)createCSSStyleSheet:(NSString *)title :(NSString *)media
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, title, media));
}
@end

@implementation DOMNamedNodeMap
GET_NUMBER(unsigned, length, unsignedIntValue)
- (DOMNode *)getNamedItem:(NSString *)name
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, name));
}
- (DOMNode *)setNamedItem:(DOMNode *)node
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, node));
}
- (DOMNode *)removeNamedItem:(NSString *)name
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, name));
}
- (DOMNode *)item:(unsigned)index
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, NUM(index)));
}
- (DOMNode *)getNamedItemNS:(NSString *)namespaceURI localName:(NSString *)localName
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, namespaceURI, localName));
}
- (DOMNode *)setNamedItemNS:(DOMNode *)node
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, node));
}
- (DOMNode *)removeNamedItemNS:(NSString *)namespaceURI localName:(NSString *)localName
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, namespaceURI, localName));
}
- (DOMNode *)getNamedItemNS:(NSString *)namespaceURI :(NSString *)localName
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, namespaceURI, localName));
}
- (DOMNode *)removeNamedItemNS:(NSString *)namespaceURI :(NSString *)localName
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, namespaceURI, localName));
}
@end

@implementation DOMNodeList
GET_NUMBER(unsigned, length, unsignedIntValue)
- (DOMNode *)item:(unsigned)index
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, NUM(index)));
}
@end

@implementation DOMProcessingInstruction
GET_OBJECT(NSString *, target)
GET_OBJECT(DOMStyleSheet *, sheet)
@end

@implementation DOMBlob
GET_NUMBER(unsigned long long, size, unsignedLongLongValue)
@end

@implementation DOMFile
GET_OBJECT(NSString *, name)
@end

@implementation DOMFileList
GET_NUMBER(unsigned, length, unsignedIntValue)
- (DOMFile *)item:(unsigned)index
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, NUM(index)));
}
@end
