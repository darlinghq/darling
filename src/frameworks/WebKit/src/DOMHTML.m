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

@implementation DOMHTMLElement
GET_OBJECT(NSString *, title)
SET_OBJECT(NSString *, setTitle)
GET_OBJECT(NSString *, lang)
SET_OBJECT(NSString *, setLang)
GET_OBJECT(NSString *, dir)
SET_OBJECT(NSString *, setDir)
GET_NUMBER(int, tabIndex, intValue)
SET_NUMBER(int, setTabIndex)
GET_OBJECT(NSString *, accessKey)
SET_OBJECT(NSString *, setAccessKey)
GET_OBJECT(NSString *, innerText)
SET_OBJECT(NSString *, setInnerText)
GET_OBJECT(NSString *, outerText)
SET_OBJECT(NSString *, setOuterText)
GET_OBJECT(NSString *, contentEditable)
SET_OBJECT(NSString *, setContentEditable)
GET_NUMBER(BOOL, isContentEditable, boolValue)
GET_OBJECT(NSString *, idName)
SET_OBJECT(NSString *, setIdName)
GET_OBJECT(DOMHTMLCollection *, children)
GET_OBJECT(NSString *, titleDisplayString)
- (void)click
{
    WKRDOMInvoke(self, _cmd, nil);
}
@end

@implementation DOMHTMLCollection
GET_NUMBER(unsigned, length, unsignedIntValue)
- (DOMNode *)item:(unsigned)index
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, NUM(index)));
}
- (DOMNode *)namedItem:(NSString *)name
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, name));
}
- (DOMNodeList *)tags:(NSString *)name
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, name));
}
@end

@implementation DOMHTMLAnchorElement
GET_OBJECT(NSString *, charset)
SET_OBJECT(NSString *, setCharset)
GET_OBJECT(NSString *, coords)
SET_OBJECT(NSString *, setCoords)
GET_OBJECT(NSString *, hreflang)
SET_OBJECT(NSString *, setHreflang)
GET_OBJECT(NSString *, name)
SET_OBJECT(NSString *, setName)
GET_OBJECT(NSString *, rel)
SET_OBJECT(NSString *, setRel)
GET_OBJECT(NSString *, rev)
SET_OBJECT(NSString *, setRev)
GET_OBJECT(NSString *, shape)
SET_OBJECT(NSString *, setShape)
GET_OBJECT(NSString *, target)
SET_OBJECT(NSString *, setTarget)
GET_OBJECT(NSString *, type)
SET_OBJECT(NSString *, setType)
GET_OBJECT(NSString *, accessKey)
SET_OBJECT(NSString *, setAccessKey)
GET_OBJECT(NSString *, text)
GET_OBJECT(NSURL *, absoluteLinkURL)
GET_OBJECT(NSString *, href)
SET_OBJECT(NSString *, setHref)
GET_OBJECT(NSString *, protocol)
GET_OBJECT(NSString *, host)
GET_OBJECT(NSString *, hostname)
GET_OBJECT(NSString *, port)
GET_OBJECT(NSString *, pathname)
GET_OBJECT(NSString *, search)
GET_OBJECT(NSString *, hashName)
@end

@implementation DOMHTMLAppletElement
GET_OBJECT(NSString *, align)
SET_OBJECT(NSString *, setAlign)
GET_OBJECT(NSString *, alt)
SET_OBJECT(NSString *, setAlt)
GET_OBJECT(NSString *, archive)
SET_OBJECT(NSString *, setArchive)
GET_OBJECT(NSString *, code)
SET_OBJECT(NSString *, setCode)
GET_OBJECT(NSString *, codeBase)
SET_OBJECT(NSString *, setCodeBase)
GET_OBJECT(NSString *, height)
SET_OBJECT(NSString *, setHeight)
GET_NUMBER(int, hspace, intValue)
SET_NUMBER(int, setHspace)
GET_OBJECT(NSString *, name)
SET_OBJECT(NSString *, setName)
GET_OBJECT(NSString *, object)
SET_OBJECT(NSString *, setObject)
GET_NUMBER(int, vspace, intValue)
SET_NUMBER(int, setVspace)
GET_OBJECT(NSString *, width)
SET_OBJECT(NSString *, setWidth)
@end

@implementation DOMHTMLAreaElement
GET_OBJECT(NSString *, alt)
SET_OBJECT(NSString *, setAlt)
GET_OBJECT(NSString *, coords)
SET_OBJECT(NSString *, setCoords)
GET_NUMBER(BOOL, noHref, boolValue)
SET_NUMBER(BOOL, setNoHref)
GET_OBJECT(NSString *, shape)
SET_OBJECT(NSString *, setShape)
GET_OBJECT(NSString *, target)
SET_OBJECT(NSString *, setTarget)
GET_OBJECT(NSString *, accessKey)
SET_OBJECT(NSString *, setAccessKey)
GET_OBJECT(NSURL *, absoluteLinkURL)
GET_OBJECT(NSString *, href)
SET_OBJECT(NSString *, setHref)
GET_OBJECT(NSString *, protocol)
GET_OBJECT(NSString *, host)
GET_OBJECT(NSString *, hostname)
GET_OBJECT(NSString *, port)
GET_OBJECT(NSString *, pathname)
GET_OBJECT(NSString *, search)
GET_OBJECT(NSString *, hashName)
@end

@implementation DOMHTMLBaseElement
GET_OBJECT(NSString *, href)
SET_OBJECT(NSString *, setHref)
GET_OBJECT(NSString *, target)
SET_OBJECT(NSString *, setTarget)
@end

@implementation DOMHTMLBaseFontElement
GET_OBJECT(NSString *, color)
SET_OBJECT(NSString *, setColor)
GET_OBJECT(NSString *, face)
SET_OBJECT(NSString *, setFace)
GET_OBJECT(NSString *, size)
SET_OBJECT(NSString *, setSize)
@end

@implementation DOMHTMLBodyElement
GET_OBJECT(NSString *, aLink)
SET_OBJECT(NSString *, setALink)
GET_OBJECT(NSString *, background)
SET_OBJECT(NSString *, setBackground)
GET_OBJECT(NSString *, bgColor)
SET_OBJECT(NSString *, setBgColor)
GET_OBJECT(NSString *, link)
SET_OBJECT(NSString *, setLink)
GET_OBJECT(NSString *, text)
SET_OBJECT(NSString *, setText)
GET_OBJECT(NSString *, vLink)
SET_OBJECT(NSString *, setVLink)
@end

@implementation DOMHTMLBRElement
GET_OBJECT(NSString *, clear)
SET_OBJECT(NSString *, setClear)
@end

@implementation DOMHTMLButtonElement
GET_NUMBER(BOOL, autofocus, boolValue)
SET_NUMBER(BOOL, setAutofocus)
GET_NUMBER(BOOL, disabled, boolValue)
SET_NUMBER(BOOL, setDisabled)
GET_OBJECT(DOMHTMLFormElement *, form)
GET_OBJECT(NSString *, type)
SET_OBJECT(NSString *, setType)
GET_OBJECT(NSString *, name)
SET_OBJECT(NSString *, setName)
GET_OBJECT(NSString *, value)
SET_OBJECT(NSString *, setValue)
GET_NUMBER(BOOL, willValidate, boolValue)
GET_OBJECT(NSString *, accessKey)
SET_OBJECT(NSString *, setAccessKey)
- (void)click
{
    WKRDOMInvoke(self, _cmd, nil);
}
@end

@implementation DOMHTMLDirectoryElement
GET_NUMBER(BOOL, compact, boolValue)
SET_NUMBER(BOOL, setCompact)
@end

@implementation DOMHTMLDivElement
GET_OBJECT(NSString *, align)
SET_OBJECT(NSString *, setAlign)
@end

@implementation DOMHTMLDListElement
GET_NUMBER(BOOL, compact, boolValue)
SET_NUMBER(BOOL, setCompact)
@end

@implementation DOMHTMLDocument
GET_OBJECT(DOMHTMLCollection *, embeds)
GET_OBJECT(DOMHTMLCollection *, plugins)
GET_OBJECT(DOMHTMLCollection *, scripts)
GET_NUMBER(int, width, intValue)
GET_NUMBER(int, height, intValue)
GET_OBJECT(NSString *, dir)
SET_OBJECT(NSString *, setDir)
GET_OBJECT(NSString *, designMode)
SET_OBJECT(NSString *, setDesignMode)
GET_OBJECT(NSString *, compatMode)
GET_OBJECT(NSString *, bgColor)
SET_OBJECT(NSString *, setBgColor)
GET_OBJECT(NSString *, fgColor)
SET_OBJECT(NSString *, setFgColor)
GET_OBJECT(NSString *, alinkColor)
SET_OBJECT(NSString *, setAlinkColor)
GET_OBJECT(NSString *, linkColor)
SET_OBJECT(NSString *, setLinkColor)
GET_OBJECT(NSString *, vlinkColor)
SET_OBJECT(NSString *, setVlinkColor)
- (void)open
{
    WKRDOMInvoke(self, _cmd, nil);
}
- (void)close
{
    WKRDOMInvoke(self, _cmd, nil);
}
- (void)write:(NSString *)text
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, text));
}
- (void)writeln:(NSString *)text
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, text));
}
- (void)clear
{
    WKRDOMInvoke(self, _cmd, nil);
}
- (void)captureEvents
{
    WKRDOMInvoke(self, _cmd, nil);
}
- (void)releaseEvents
{
    WKRDOMInvoke(self, _cmd, nil);
}
- (DOMDocumentFragment *)createDocumentFragmentWithMarkupString:(NSString *)markupString baseURL:(NSURL *)baseURL
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, markupString, baseURL));
}
- (DOMDocumentFragment *)createDocumentFragmentWithText:(NSString *)text
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, text));
}
@end

@implementation DOMHTMLEmbedElement
GET_OBJECT(NSString *, align)
SET_OBJECT(NSString *, setAlign)
GET_NUMBER(int, height, intValue)
SET_NUMBER(int, setHeight)
GET_OBJECT(NSString *, name)
SET_OBJECT(NSString *, setName)
GET_OBJECT(NSString *, src)
SET_OBJECT(NSString *, setSrc)
GET_OBJECT(NSString *, type)
SET_OBJECT(NSString *, setType)
GET_NUMBER(int, width, intValue)
SET_NUMBER(int, setWidth)
@end

@implementation DOMHTMLFieldSetElement
GET_OBJECT(DOMHTMLFormElement *, form)
@end

@implementation DOMHTMLFontElement
GET_OBJECT(NSString *, color)
SET_OBJECT(NSString *, setColor)
GET_OBJECT(NSString *, face)
SET_OBJECT(NSString *, setFace)
GET_OBJECT(NSString *, size)
SET_OBJECT(NSString *, setSize)
@end

@implementation DOMHTMLFormElement
GET_OBJECT(NSString *, acceptCharset)
SET_OBJECT(NSString *, setAcceptCharset)
GET_OBJECT(NSString *, action)
SET_OBJECT(NSString *, setAction)
GET_OBJECT(NSString *, enctype)
SET_OBJECT(NSString *, setEnctype)
GET_OBJECT(NSString *, encoding)
SET_OBJECT(NSString *, setEncoding)
GET_OBJECT(NSString *, method)
SET_OBJECT(NSString *, setMethod)
GET_OBJECT(NSString *, name)
SET_OBJECT(NSString *, setName)
GET_OBJECT(NSString *, target)
SET_OBJECT(NSString *, setTarget)
GET_OBJECT(DOMHTMLCollection *, elements)
GET_NUMBER(int, length, intValue)
- (void)submit
{
    WKRDOMInvoke(self, _cmd, nil);
}
- (void)reset
{
    WKRDOMInvoke(self, _cmd, nil);
}
@end

@implementation DOMHTMLFrameElement
GET_OBJECT(NSString *, frameBorder)
SET_OBJECT(NSString *, setFrameBorder)
GET_OBJECT(NSString *, longDesc)
SET_OBJECT(NSString *, setLongDesc)
GET_OBJECT(NSString *, marginHeight)
SET_OBJECT(NSString *, setMarginHeight)
GET_OBJECT(NSString *, marginWidth)
SET_OBJECT(NSString *, setMarginWidth)
GET_OBJECT(NSString *, name)
SET_OBJECT(NSString *, setName)
GET_NUMBER(BOOL, noResize, boolValue)
SET_NUMBER(BOOL, setNoResize)
GET_OBJECT(NSString *, scrolling)
SET_OBJECT(NSString *, setScrolling)
GET_OBJECT(NSString *, src)
SET_OBJECT(NSString *, setSrc)
GET_OBJECT(DOMDocument *, contentDocument)
GET_OBJECT(DOMAbstractView *, contentWindow)
GET_OBJECT(NSString *, location)
SET_OBJECT(NSString *, setLocation)
GET_NUMBER(int, width, intValue)
GET_NUMBER(int, height, intValue)
GET_OBJECT(WebFrame *, contentFrame)
@end

@implementation DOMHTMLFrameSetElement
GET_OBJECT(NSString *, cols)
SET_OBJECT(NSString *, setCols)
GET_OBJECT(NSString *, rows)
SET_OBJECT(NSString *, setRows)
@end

@implementation DOMHTMLHeadElement
GET_OBJECT(NSString *, profile)
SET_OBJECT(NSString *, setProfile)
@end

@implementation DOMHTMLHeadingElement
GET_OBJECT(NSString *, align)
SET_OBJECT(NSString *, setAlign)
@end

@implementation DOMHTMLHRElement
GET_OBJECT(NSString *, align)
SET_OBJECT(NSString *, setAlign)
GET_NUMBER(BOOL, noShade, boolValue)
SET_NUMBER(BOOL, setNoShade)
GET_OBJECT(NSString *, size)
SET_OBJECT(NSString *, setSize)
GET_OBJECT(NSString *, width)
SET_OBJECT(NSString *, setWidth)
@end

@implementation DOMHTMLHtmlElement
GET_OBJECT(NSString *, version)
SET_OBJECT(NSString *, setVersion)
@end

@implementation DOMHTMLIFrameElement
GET_OBJECT(NSString *, align)
SET_OBJECT(NSString *, setAlign)
GET_OBJECT(NSString *, frameBorder)
SET_OBJECT(NSString *, setFrameBorder)
GET_OBJECT(NSString *, height)
SET_OBJECT(NSString *, setHeight)
GET_OBJECT(NSString *, longDesc)
SET_OBJECT(NSString *, setLongDesc)
GET_OBJECT(NSString *, marginHeight)
SET_OBJECT(NSString *, setMarginHeight)
GET_OBJECT(NSString *, marginWidth)
SET_OBJECT(NSString *, setMarginWidth)
GET_OBJECT(NSString *, name)
SET_OBJECT(NSString *, setName)
GET_OBJECT(NSString *, scrolling)
SET_OBJECT(NSString *, setScrolling)
GET_OBJECT(NSString *, src)
SET_OBJECT(NSString *, setSrc)
GET_OBJECT(NSString *, width)
SET_OBJECT(NSString *, setWidth)
GET_OBJECT(DOMDocument *, contentDocument)
GET_OBJECT(DOMAbstractView *, contentWindow)
GET_OBJECT(WebFrame *, contentFrame)
@end

@implementation DOMHTMLImageElement
GET_OBJECT(NSString *, name)
SET_OBJECT(NSString *, setName)
GET_OBJECT(NSString *, align)
SET_OBJECT(NSString *, setAlign)
GET_OBJECT(NSString *, alt)
SET_OBJECT(NSString *, setAlt)
GET_OBJECT(NSString *, border)
SET_OBJECT(NSString *, setBorder)
GET_NUMBER(int, height, intValue)
SET_NUMBER(int, setHeight)
GET_NUMBER(int, hspace, intValue)
SET_NUMBER(int, setHspace)
GET_NUMBER(BOOL, isMap, boolValue)
SET_NUMBER(BOOL, setIsMap)
GET_OBJECT(NSString *, longDesc)
SET_OBJECT(NSString *, setLongDesc)
GET_OBJECT(NSString *, src)
SET_OBJECT(NSString *, setSrc)
GET_OBJECT(NSString *, useMap)
SET_OBJECT(NSString *, setUseMap)
GET_NUMBER(int, vspace, intValue)
SET_NUMBER(int, setVspace)
GET_NUMBER(int, width, intValue)
SET_NUMBER(int, setWidth)
GET_NUMBER(BOOL, complete, boolValue)
GET_OBJECT(NSString *, lowsrc)
SET_OBJECT(NSString *, setLowsrc)
GET_NUMBER(int, naturalHeight, intValue)
GET_NUMBER(int, naturalWidth, intValue)
GET_NUMBER(int, x, intValue)
GET_NUMBER(int, y, intValue)
GET_OBJECT(NSString *, altDisplayString)
GET_OBJECT(NSURL *, absoluteImageURL)
@end

@implementation DOMHTMLInputElement
GET_OBJECT(NSString *, accept)
SET_OBJECT(NSString *, setAccept)
GET_OBJECT(NSString *, alt)
SET_OBJECT(NSString *, setAlt)
GET_NUMBER(BOOL, autofocus, boolValue)
SET_NUMBER(BOOL, setAutofocus)
GET_NUMBER(BOOL, defaultChecked, boolValue)
SET_NUMBER(BOOL, setDefaultChecked)
GET_NUMBER(BOOL, checked, boolValue)
SET_NUMBER(BOOL, setChecked)
GET_NUMBER(BOOL, disabled, boolValue)
SET_NUMBER(BOOL, setDisabled)
GET_OBJECT(DOMHTMLFormElement *, form)
GET_OBJECT(DOMFileList *, files)
SET_OBJECT(DOMFileList *, setFiles)
GET_NUMBER(BOOL, indeterminate, boolValue)
SET_NUMBER(BOOL, setIndeterminate)
GET_NUMBER(int, maxLength, intValue)
SET_NUMBER(int, setMaxLength)
GET_NUMBER(BOOL, multiple, boolValue)
SET_NUMBER(BOOL, setMultiple)
GET_OBJECT(NSString *, name)
SET_OBJECT(NSString *, setName)
GET_NUMBER(BOOL, readOnly, boolValue)
SET_NUMBER(BOOL, setReadOnly)
GET_OBJECT(NSString *, size)
SET_OBJECT(NSString *, setSize)
GET_OBJECT(NSString *, src)
SET_OBJECT(NSString *, setSrc)
GET_OBJECT(NSString *, type)
SET_OBJECT(NSString *, setType)
GET_OBJECT(NSString *, defaultValue)
SET_OBJECT(NSString *, setDefaultValue)
GET_OBJECT(NSString *, value)
SET_OBJECT(NSString *, setValue)
GET_NUMBER(BOOL, willValidate, boolValue)
GET_NUMBER(int, selectionStart, intValue)
SET_NUMBER(int, setSelectionStart)
GET_NUMBER(int, selectionEnd, intValue)
SET_NUMBER(int, setSelectionEnd)
GET_OBJECT(NSString *, align)
SET_OBJECT(NSString *, setAlign)
GET_OBJECT(NSString *, useMap)
SET_OBJECT(NSString *, setUseMap)
GET_OBJECT(NSString *, accessKey)
SET_OBJECT(NSString *, setAccessKey)
GET_OBJECT(NSString *, altDisplayString)
GET_OBJECT(NSURL *, absoluteImageURL)
- (void)select
{
    WKRDOMInvoke(self, _cmd, nil);
}
- (void)setSelectionRange:(int)start end:(int)end
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, NUM(start), NUM(end)));
}
- (void)click
{
    WKRDOMInvoke(self, _cmd, nil);
}
@end

@implementation DOMHTMLLabelElement
GET_OBJECT(DOMHTMLFormElement *, form)
GET_OBJECT(NSString *, htmlFor)
SET_OBJECT(NSString *, setHtmlFor)
GET_OBJECT(NSString *, accessKey)
SET_OBJECT(NSString *, setAccessKey)
@end

@implementation DOMHTMLLegendElement
GET_OBJECT(DOMHTMLFormElement *, form)
GET_OBJECT(NSString *, align)
SET_OBJECT(NSString *, setAlign)
GET_OBJECT(NSString *, accessKey)
SET_OBJECT(NSString *, setAccessKey)
@end

@implementation DOMHTMLLIElement
GET_OBJECT(NSString *, type)
SET_OBJECT(NSString *, setType)
GET_NUMBER(int, value, intValue)
SET_NUMBER(int, setValue)
@end

@implementation DOMHTMLLinkElement
GET_NUMBER(BOOL, disabled, boolValue)
SET_NUMBER(BOOL, setDisabled)
GET_OBJECT(NSString *, charset)
SET_OBJECT(NSString *, setCharset)
GET_OBJECT(NSString *, href)
SET_OBJECT(NSString *, setHref)
GET_OBJECT(NSString *, hreflang)
SET_OBJECT(NSString *, setHreflang)
GET_OBJECT(NSString *, media)
SET_OBJECT(NSString *, setMedia)
GET_OBJECT(NSString *, rel)
SET_OBJECT(NSString *, setRel)
GET_OBJECT(NSString *, rev)
SET_OBJECT(NSString *, setRev)
GET_OBJECT(NSString *, target)
SET_OBJECT(NSString *, setTarget)
GET_OBJECT(NSString *, type)
SET_OBJECT(NSString *, setType)
GET_OBJECT(DOMStyleSheet *, sheet)
GET_OBJECT(NSURL *, absoluteLinkURL)
@end

@implementation DOMHTMLMapElement
GET_OBJECT(DOMHTMLCollection *, areas)
GET_OBJECT(NSString *, name)
SET_OBJECT(NSString *, setName)
@end

@implementation DOMHTMLMarqueeElement
- (void)start
{
    WKRDOMInvoke(self, _cmd, nil);
}
- (void)stop
{
    WKRDOMInvoke(self, _cmd, nil);
}
@end

@implementation DOMHTMLMenuElement
GET_NUMBER(BOOL, compact, boolValue)
SET_NUMBER(BOOL, setCompact)
@end

@implementation DOMHTMLMetaElement
GET_OBJECT(NSString *, content)
SET_OBJECT(NSString *, setContent)
GET_OBJECT(NSString *, httpEquiv)
SET_OBJECT(NSString *, setHttpEquiv)
GET_OBJECT(NSString *, name)
SET_OBJECT(NSString *, setName)
GET_OBJECT(NSString *, scheme)
SET_OBJECT(NSString *, setScheme)
@end

@implementation DOMHTMLModElement
GET_OBJECT(NSString *, cite)
SET_OBJECT(NSString *, setCite)
GET_OBJECT(NSString *, dateTime)
SET_OBJECT(NSString *, setDateTime)
@end

@implementation DOMHTMLObjectElement
GET_OBJECT(DOMHTMLFormElement *, form)
GET_OBJECT(NSString *, code)
SET_OBJECT(NSString *, setCode)
GET_OBJECT(NSString *, align)
SET_OBJECT(NSString *, setAlign)
GET_OBJECT(NSString *, archive)
SET_OBJECT(NSString *, setArchive)
GET_OBJECT(NSString *, border)
SET_OBJECT(NSString *, setBorder)
GET_OBJECT(NSString *, codeBase)
SET_OBJECT(NSString *, setCodeBase)
GET_OBJECT(NSString *, codeType)
SET_OBJECT(NSString *, setCodeType)
GET_OBJECT(NSString *, data)
SET_OBJECT(NSString *, setData)
GET_NUMBER(BOOL, declare, boolValue)
SET_NUMBER(BOOL, setDeclare)
GET_OBJECT(NSString *, height)
SET_OBJECT(NSString *, setHeight)
GET_NUMBER(int, hspace, intValue)
SET_NUMBER(int, setHspace)
GET_OBJECT(NSString *, name)
SET_OBJECT(NSString *, setName)
GET_OBJECT(NSString *, standby)
SET_OBJECT(NSString *, setStandby)
GET_OBJECT(NSString *, type)
SET_OBJECT(NSString *, setType)
GET_OBJECT(NSString *, useMap)
SET_OBJECT(NSString *, setUseMap)
GET_NUMBER(int, vspace, intValue)
SET_NUMBER(int, setVspace)
GET_OBJECT(NSString *, width)
SET_OBJECT(NSString *, setWidth)
GET_OBJECT(DOMDocument *, contentDocument)
GET_OBJECT(NSURL *, absoluteImageURL)
GET_OBJECT(WebFrame *, contentFrame)
@end

@implementation DOMHTMLOListElement
GET_NUMBER(BOOL, compact, boolValue)
SET_NUMBER(BOOL, setCompact)
GET_NUMBER(int, start, intValue)
SET_NUMBER(int, setStart)
GET_OBJECT(NSString *, type)
SET_OBJECT(NSString *, setType)
@end

@implementation DOMHTMLOptGroupElement
GET_NUMBER(BOOL, disabled, boolValue)
SET_NUMBER(BOOL, setDisabled)
GET_OBJECT(NSString *, label)
SET_OBJECT(NSString *, setLabel)
@end

@implementation DOMHTMLOptionElement
GET_NUMBER(BOOL, disabled, boolValue)
SET_NUMBER(BOOL, setDisabled)
GET_OBJECT(DOMHTMLFormElement *, form)
GET_OBJECT(NSString *, label)
SET_OBJECT(NSString *, setLabel)
GET_NUMBER(BOOL, defaultSelected, boolValue)
SET_NUMBER(BOOL, setDefaultSelected)
GET_NUMBER(BOOL, selected, boolValue)
SET_NUMBER(BOOL, setSelected)
GET_OBJECT(NSString *, value)
SET_OBJECT(NSString *, setValue)
GET_OBJECT(NSString *, text)
GET_NUMBER(int, index, intValue)
@end

@implementation DOMHTMLOptionsCollection
GET_NUMBER(int, selectedIndex, intValue)
SET_NUMBER(int, setSelectedIndex)
GET_NUMBER(unsigned, length, unsignedIntValue)
SET_NUMBER(unsigned, setLength)
- (DOMNode *)namedItem:(NSString *)name
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, name));
}
- (void)add:(DOMHTMLOptionElement *)option index:(unsigned)index
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, option, NUM(index)));
}
- (void)remove:(unsigned)index
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, NUM(index)));
}
- (DOMNode *)item:(unsigned)index
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, NUM(index)));
}
@end

@implementation DOMHTMLParagraphElement
GET_OBJECT(NSString *, align)
SET_OBJECT(NSString *, setAlign)
@end

@implementation DOMHTMLParamElement
GET_OBJECT(NSString *, name)
SET_OBJECT(NSString *, setName)
GET_OBJECT(NSString *, type)
SET_OBJECT(NSString *, setType)
GET_OBJECT(NSString *, value)
SET_OBJECT(NSString *, setValue)
GET_OBJECT(NSString *, valueType)
SET_OBJECT(NSString *, setValueType)
@end

@implementation DOMHTMLPreElement
GET_NUMBER(int, width, intValue)
SET_NUMBER(int, setWidth)
GET_NUMBER(BOOL, wrap, boolValue)
SET_NUMBER(BOOL, setWrap)
@end

@implementation DOMHTMLQuoteElement
GET_OBJECT(NSString *, cite)
SET_OBJECT(NSString *, setCite)
@end

@implementation DOMHTMLScriptElement
GET_OBJECT(NSString *, text)
SET_OBJECT(NSString *, setText)
GET_OBJECT(NSString *, htmlFor)
SET_OBJECT(NSString *, setHtmlFor)
GET_OBJECT(NSString *, event)
SET_OBJECT(NSString *, setEvent)
GET_OBJECT(NSString *, charset)
SET_OBJECT(NSString *, setCharset)
GET_NUMBER(BOOL, defer, boolValue)
SET_NUMBER(BOOL, setDefer)
GET_OBJECT(NSString *, src)
SET_OBJECT(NSString *, setSrc)
GET_OBJECT(NSString *, type)
SET_OBJECT(NSString *, setType)
@end

@implementation DOMHTMLSelectElement
GET_NUMBER(BOOL, autofocus, boolValue)
SET_NUMBER(BOOL, setAutofocus)
GET_NUMBER(BOOL, disabled, boolValue)
SET_NUMBER(BOOL, setDisabled)
GET_OBJECT(DOMHTMLFormElement *, form)
GET_NUMBER(BOOL, multiple, boolValue)
SET_NUMBER(BOOL, setMultiple)
GET_OBJECT(NSString *, name)
SET_OBJECT(NSString *, setName)
GET_NUMBER(int, size, intValue)
SET_NUMBER(int, setSize)
GET_OBJECT(NSString *, type)
GET_OBJECT(DOMHTMLOptionsCollection *, options)
GET_NUMBER(int, length, intValue)
GET_NUMBER(int, selectedIndex, intValue)
SET_NUMBER(int, setSelectedIndex)
GET_OBJECT(NSString *, value)
SET_OBJECT(NSString *, setValue)
GET_NUMBER(BOOL, willValidate, boolValue)
- (DOMNode *)item:(unsigned)index
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, NUM(index)));
}
- (DOMNode *)namedItem:(NSString *)name
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, name));
}
- (void)add:(DOMHTMLElement *)element before:(DOMHTMLElement *)before
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, element, before));
}
- (void)remove:(int)index
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, NUM(index)));
}
- (void)add:(DOMHTMLElement *)element :(DOMHTMLElement *)before
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, element, before));
}
@end

@implementation DOMHTMLStyleElement
GET_NUMBER(BOOL, disabled, boolValue)
SET_NUMBER(BOOL, setDisabled)
GET_OBJECT(NSString *, media)
SET_OBJECT(NSString *, setMedia)
GET_OBJECT(NSString *, type)
SET_OBJECT(NSString *, setType)
GET_OBJECT(DOMStyleSheet *, sheet)
@end

@implementation DOMHTMLTableCaptionElement
GET_OBJECT(NSString *, align)
SET_OBJECT(NSString *, setAlign)
@end

@implementation DOMHTMLTableCellElement
GET_NUMBER(int, cellIndex, intValue)
GET_OBJECT(NSString *, align)
SET_OBJECT(NSString *, setAlign)
GET_OBJECT(NSString *, axis)
SET_OBJECT(NSString *, setAxis)
GET_OBJECT(NSString *, bgColor)
SET_OBJECT(NSString *, setBgColor)
GET_OBJECT(NSString *, ch)
SET_OBJECT(NSString *, setCh)
GET_OBJECT(NSString *, chOff)
SET_OBJECT(NSString *, setChOff)
GET_NUMBER(int, colSpan, intValue)
SET_NUMBER(int, setColSpan)
GET_NUMBER(int, rowSpan, intValue)
SET_NUMBER(int, setRowSpan)
GET_OBJECT(NSString *, headers)
SET_OBJECT(NSString *, setHeaders)
GET_OBJECT(NSString *, height)
SET_OBJECT(NSString *, setHeight)
GET_NUMBER(BOOL, noWrap, boolValue)
SET_NUMBER(BOOL, setNoWrap)
GET_OBJECT(NSString *, vAlign)
SET_OBJECT(NSString *, setVAlign)
GET_OBJECT(NSString *, width)
SET_OBJECT(NSString *, setWidth)
GET_OBJECT(NSString *, abbr)
SET_OBJECT(NSString *, setAbbr)
GET_OBJECT(NSString *, scope)
SET_OBJECT(NSString *, setScope)
@end

@implementation DOMHTMLTableColElement
GET_OBJECT(NSString *, align)
SET_OBJECT(NSString *, setAlign)
GET_OBJECT(NSString *, ch)
SET_OBJECT(NSString *, setCh)
GET_OBJECT(NSString *, chOff)
SET_OBJECT(NSString *, setChOff)
GET_NUMBER(int, span, intValue)
SET_NUMBER(int, setSpan)
GET_OBJECT(NSString *, vAlign)
SET_OBJECT(NSString *, setVAlign)
GET_OBJECT(NSString *, width)
SET_OBJECT(NSString *, setWidth)
@end

@implementation DOMHTMLTableElement
GET_OBJECT(DOMHTMLTableCaptionElement *, caption)
SET_OBJECT(DOMHTMLTableCaptionElement *, setCaption)
GET_OBJECT(DOMHTMLTableSectionElement *, tHead)
SET_OBJECT(DOMHTMLTableSectionElement *, setTHead)
GET_OBJECT(DOMHTMLTableSectionElement *, tFoot)
SET_OBJECT(DOMHTMLTableSectionElement *, setTFoot)
GET_OBJECT(DOMHTMLCollection *, rows)
GET_OBJECT(DOMHTMLCollection *, tBodies)
GET_OBJECT(NSString *, align)
SET_OBJECT(NSString *, setAlign)
GET_OBJECT(NSString *, bgColor)
SET_OBJECT(NSString *, setBgColor)
GET_OBJECT(NSString *, border)
SET_OBJECT(NSString *, setBorder)
GET_OBJECT(NSString *, cellPadding)
SET_OBJECT(NSString *, setCellPadding)
GET_OBJECT(NSString *, cellSpacing)
SET_OBJECT(NSString *, setCellSpacing)
GET_OBJECT(NSString *, frameBorders)
SET_OBJECT(NSString *, setFrameBorders)
GET_OBJECT(NSString *, rules)
SET_OBJECT(NSString *, setRules)
GET_OBJECT(NSString *, summary)
SET_OBJECT(NSString *, setSummary)
GET_OBJECT(NSString *, width)
SET_OBJECT(NSString *, setWidth)
GET_OBJECT(DOMHTMLElement *, createTHead)
- (void)deleteTHead
{
    WKRDOMInvoke(self, _cmd, nil);
}
GET_OBJECT(DOMHTMLElement *, createTFoot)
- (void)deleteTFoot
{
    WKRDOMInvoke(self, _cmd, nil);
}
GET_OBJECT(DOMHTMLElement *, createCaption)
- (void)deleteCaption
{
    WKRDOMInvoke(self, _cmd, nil);
}
- (DOMHTMLElement *)insertRow:(int)index
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, NUM(index)));
}
- (void)deleteRow:(int)index
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, NUM(index)));
}
@end

@implementation DOMHTMLTableRowElement
GET_NUMBER(int, rowIndex, intValue)
GET_NUMBER(int, sectionRowIndex, intValue)
GET_OBJECT(DOMHTMLCollection *, cells)
GET_OBJECT(NSString *, align)
SET_OBJECT(NSString *, setAlign)
GET_OBJECT(NSString *, bgColor)
SET_OBJECT(NSString *, setBgColor)
GET_OBJECT(NSString *, ch)
SET_OBJECT(NSString *, setCh)
GET_OBJECT(NSString *, chOff)
SET_OBJECT(NSString *, setChOff)
GET_OBJECT(NSString *, vAlign)
SET_OBJECT(NSString *, setVAlign)
- (DOMHTMLElement *)insertCell:(int)index
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, NUM(index)));
}
- (void)deleteCell:(int)index
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, NUM(index)));
}
@end

@implementation DOMHTMLTableSectionElement
GET_OBJECT(NSString *, align)
SET_OBJECT(NSString *, setAlign)
GET_OBJECT(NSString *, ch)
SET_OBJECT(NSString *, setCh)
GET_OBJECT(NSString *, chOff)
SET_OBJECT(NSString *, setChOff)
GET_OBJECT(NSString *, vAlign)
SET_OBJECT(NSString *, setVAlign)
GET_OBJECT(DOMHTMLCollection *, rows)
- (DOMHTMLElement *)insertRow:(int)index
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, NUM(index)));
}
- (void)deleteRow:(int)index
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, NUM(index)));
}
@end

@implementation DOMHTMLTextAreaElement
GET_NUMBER(BOOL, autofocus, boolValue)
SET_NUMBER(BOOL, setAutofocus)
GET_NUMBER(BOOL, disabled, boolValue)
SET_NUMBER(BOOL, setDisabled)
GET_OBJECT(DOMHTMLFormElement *, form)
GET_OBJECT(NSString *, name)
SET_OBJECT(NSString *, setName)
GET_NUMBER(BOOL, readOnly, boolValue)
SET_NUMBER(BOOL, setReadOnly)
GET_NUMBER(int, rows, intValue)
SET_NUMBER(int, setRows)
GET_NUMBER(int, cols, intValue)
SET_NUMBER(int, setCols)
GET_OBJECT(NSString *, type)
GET_OBJECT(NSString *, defaultValue)
SET_OBJECT(NSString *, setDefaultValue)
GET_OBJECT(NSString *, value)
SET_OBJECT(NSString *, setValue)
GET_NUMBER(BOOL, willValidate, boolValue)
GET_NUMBER(int, selectionStart, intValue)
SET_NUMBER(int, setSelectionStart)
GET_NUMBER(int, selectionEnd, intValue)
SET_NUMBER(int, setSelectionEnd)
GET_OBJECT(NSString *, accessKey)
SET_OBJECT(NSString *, setAccessKey)
- (void)select
{
    WKRDOMInvoke(self, _cmd, nil);
}
- (void)setSelectionRange:(int)start end:(int)end
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, NUM(start), NUM(end)));
}
@end

@implementation DOMHTMLTitleElement
GET_OBJECT(NSString *, text)
SET_OBJECT(NSString *, setText)
@end

@implementation DOMHTMLUListElement
GET_NUMBER(BOOL, compact, boolValue)
SET_NUMBER(BOOL, setCompact)
GET_OBJECT(NSString *, type)
SET_OBJECT(NSString *, setType)
@end
