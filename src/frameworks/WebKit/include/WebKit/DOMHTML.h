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

// The elements of HTML documents.

#import <WebKit/DOMCore.h>

@class DOMAbstractView, DOMHTMLCollection, DOMHTMLElement, DOMHTMLFormElement, DOMHTMLOptionElement,
    DOMHTMLOptionsCollection, DOMHTMLTableCaptionElement, DOMHTMLTableSectionElement, DOMStyleSheet, WebFrame;

@interface DOMHTMLElement : DOMElement
- (NSString *)title;
- (void)setTitle:(NSString *)value;
- (NSString *)lang;
- (void)setLang:(NSString *)value;
- (NSString *)dir;
- (void)setDir:(NSString *)value;
- (int)tabIndex;
- (void)setTabIndex:(int)value;
- (NSString *)accessKey;
- (void)setAccessKey:(NSString *)value;
- (NSString *)innerText;
- (void)setInnerText:(NSString *)value;
- (NSString *)outerText;
- (void)setOuterText:(NSString *)value;
- (NSString *)contentEditable;
- (void)setContentEditable:(NSString *)value;
- (BOOL)isContentEditable;
- (NSString *)idName;
- (void)setIdName:(NSString *)value;
- (DOMHTMLCollection *)children;
- (NSString *)titleDisplayString;
- (void)click;
@end

@interface DOMHTMLCollection : DOMObject
- (unsigned)length;
- (DOMNode *)item:(unsigned)index;
- (DOMNode *)namedItem:(NSString *)name;
- (DOMNodeList *)tags:(NSString *)name;
@end

@interface DOMHTMLAnchorElement : DOMHTMLElement
- (NSString *)charset;
- (void)setCharset:(NSString *)value;
- (NSString *)coords;
- (void)setCoords:(NSString *)value;
- (NSString *)hreflang;
- (void)setHreflang:(NSString *)value;
- (NSString *)name;
- (void)setName:(NSString *)value;
- (NSString *)rel;
- (void)setRel:(NSString *)value;
- (NSString *)rev;
- (void)setRev:(NSString *)value;
- (NSString *)shape;
- (void)setShape:(NSString *)value;
- (NSString *)target;
- (void)setTarget:(NSString *)value;
- (NSString *)type;
- (void)setType:(NSString *)value;
- (NSString *)accessKey;
- (void)setAccessKey:(NSString *)value;
- (NSString *)text;
- (NSURL *)absoluteLinkURL;
- (NSString *)href;
- (void)setHref:(NSString *)value;
- (NSString *)protocol;
- (NSString *)host;
- (NSString *)hostname;
- (NSString *)port;
- (NSString *)pathname;
- (NSString *)search;
- (NSString *)hashName;
@end

@interface DOMHTMLAppletElement : DOMHTMLElement
- (NSString *)align;
- (void)setAlign:(NSString *)value;
- (NSString *)alt;
- (void)setAlt:(NSString *)value;
- (NSString *)archive;
- (void)setArchive:(NSString *)value;
- (NSString *)code;
- (void)setCode:(NSString *)value;
- (NSString *)codeBase;
- (void)setCodeBase:(NSString *)value;
- (NSString *)height;
- (void)setHeight:(NSString *)value;
- (int)hspace;
- (void)setHspace:(int)value;
- (NSString *)name;
- (void)setName:(NSString *)value;
- (NSString *)object;
- (void)setObject:(NSString *)value;
- (int)vspace;
- (void)setVspace:(int)value;
- (NSString *)width;
- (void)setWidth:(NSString *)value;
@end

@interface DOMHTMLAreaElement : DOMHTMLElement
- (NSString *)alt;
- (void)setAlt:(NSString *)value;
- (NSString *)coords;
- (void)setCoords:(NSString *)value;
- (BOOL)noHref;
- (void)setNoHref:(BOOL)value;
- (NSString *)shape;
- (void)setShape:(NSString *)value;
- (NSString *)target;
- (void)setTarget:(NSString *)value;
- (NSString *)accessKey;
- (void)setAccessKey:(NSString *)value;
- (NSURL *)absoluteLinkURL;
- (NSString *)href;
- (void)setHref:(NSString *)value;
- (NSString *)protocol;
- (NSString *)host;
- (NSString *)hostname;
- (NSString *)port;
- (NSString *)pathname;
- (NSString *)search;
- (NSString *)hashName;
@end

@interface DOMHTMLBaseElement : DOMHTMLElement
- (NSString *)href;
- (void)setHref:(NSString *)value;
- (NSString *)target;
- (void)setTarget:(NSString *)value;
@end

@interface DOMHTMLBaseFontElement : DOMHTMLElement
- (NSString *)color;
- (void)setColor:(NSString *)value;
- (NSString *)face;
- (void)setFace:(NSString *)value;
- (NSString *)size;
- (void)setSize:(NSString *)value;
@end

@interface DOMHTMLBodyElement : DOMHTMLElement
- (NSString *)aLink;
- (void)setALink:(NSString *)value;
- (NSString *)background;
- (void)setBackground:(NSString *)value;
- (NSString *)bgColor;
- (void)setBgColor:(NSString *)value;
- (NSString *)link;
- (void)setLink:(NSString *)value;
- (NSString *)text;
- (void)setText:(NSString *)value;
- (NSString *)vLink;
- (void)setVLink:(NSString *)value;
@end

@interface DOMHTMLBRElement : DOMHTMLElement
- (NSString *)clear;
- (void)setClear:(NSString *)value;
@end

@interface DOMHTMLButtonElement : DOMHTMLElement
- (BOOL)autofocus;
- (void)setAutofocus:(BOOL)value;
- (BOOL)disabled;
- (void)setDisabled:(BOOL)value;
- (DOMHTMLFormElement *)form;
- (NSString *)type;
- (void)setType:(NSString *)value;
- (NSString *)name;
- (void)setName:(NSString *)value;
- (NSString *)value;
- (void)setValue:(NSString *)value;
- (BOOL)willValidate;
- (NSString *)accessKey;
- (void)setAccessKey:(NSString *)value;
- (void)click;
@end

@interface DOMHTMLDirectoryElement : DOMHTMLElement
- (BOOL)compact;
- (void)setCompact:(BOOL)value;
@end

@interface DOMHTMLDivElement : DOMHTMLElement
- (NSString *)align;
- (void)setAlign:(NSString *)value;
@end

@interface DOMHTMLDListElement : DOMHTMLElement
- (BOOL)compact;
- (void)setCompact:(BOOL)value;
@end

@interface DOMHTMLDocument : DOMDocument
- (DOMHTMLCollection *)embeds;
- (DOMHTMLCollection *)plugins;
- (DOMHTMLCollection *)scripts;
- (int)width;
- (int)height;
- (NSString *)dir;
- (void)setDir:(NSString *)value;
- (NSString *)designMode;
- (void)setDesignMode:(NSString *)value;
- (NSString *)compatMode;
- (NSString *)bgColor;
- (void)setBgColor:(NSString *)value;
- (NSString *)fgColor;
- (void)setFgColor:(NSString *)value;
- (NSString *)alinkColor;
- (void)setAlinkColor:(NSString *)value;
- (NSString *)linkColor;
- (void)setLinkColor:(NSString *)value;
- (NSString *)vlinkColor;
- (void)setVlinkColor:(NSString *)value;
- (void)open;
- (void)close;
- (void)write:(NSString *)text;
- (void)writeln:(NSString *)text;
- (void)clear;
- (void)captureEvents;
- (void)releaseEvents;
- (DOMDocumentFragment *)createDocumentFragmentWithMarkupString:(NSString *)markupString baseURL:(NSURL *)baseURL;
- (DOMDocumentFragment *)createDocumentFragmentWithText:(NSString *)text;
@end

@interface DOMHTMLEmbedElement : DOMHTMLElement
- (NSString *)align;
- (void)setAlign:(NSString *)value;
- (int)height;
- (void)setHeight:(int)value;
- (NSString *)name;
- (void)setName:(NSString *)value;
- (NSString *)src;
- (void)setSrc:(NSString *)value;
- (NSString *)type;
- (void)setType:(NSString *)value;
- (int)width;
- (void)setWidth:(int)value;
@end

@interface DOMHTMLFieldSetElement : DOMHTMLElement
- (DOMHTMLFormElement *)form;
@end

@interface DOMHTMLFontElement : DOMHTMLElement
- (NSString *)color;
- (void)setColor:(NSString *)value;
- (NSString *)face;
- (void)setFace:(NSString *)value;
- (NSString *)size;
- (void)setSize:(NSString *)value;
@end

@interface DOMHTMLFormElement : DOMHTMLElement
- (NSString *)acceptCharset;
- (void)setAcceptCharset:(NSString *)value;
- (NSString *)action;
- (void)setAction:(NSString *)value;
- (NSString *)enctype;
- (void)setEnctype:(NSString *)value;
- (NSString *)encoding;
- (void)setEncoding:(NSString *)value;
- (NSString *)method;
- (void)setMethod:(NSString *)value;
- (NSString *)name;
- (void)setName:(NSString *)value;
- (NSString *)target;
- (void)setTarget:(NSString *)value;
- (DOMHTMLCollection *)elements;
- (int)length;
- (void)submit;
- (void)reset;
@end

@interface DOMHTMLFrameElement : DOMHTMLElement
- (NSString *)frameBorder;
- (void)setFrameBorder:(NSString *)value;
- (NSString *)longDesc;
- (void)setLongDesc:(NSString *)value;
- (NSString *)marginHeight;
- (void)setMarginHeight:(NSString *)value;
- (NSString *)marginWidth;
- (void)setMarginWidth:(NSString *)value;
- (NSString *)name;
- (void)setName:(NSString *)value;
- (BOOL)noResize;
- (void)setNoResize:(BOOL)value;
- (NSString *)scrolling;
- (void)setScrolling:(NSString *)value;
- (NSString *)src;
- (void)setSrc:(NSString *)value;
- (DOMDocument *)contentDocument;
- (DOMAbstractView *)contentWindow;
- (NSString *)location;
- (void)setLocation:(NSString *)value;
- (int)width;
- (int)height;
- (WebFrame *)contentFrame;
@end

@interface DOMHTMLFrameSetElement : DOMHTMLElement
- (NSString *)cols;
- (void)setCols:(NSString *)value;
- (NSString *)rows;
- (void)setRows:(NSString *)value;
@end

@interface DOMHTMLHeadElement : DOMHTMLElement
- (NSString *)profile;
- (void)setProfile:(NSString *)value;
@end

@interface DOMHTMLHeadingElement : DOMHTMLElement
- (NSString *)align;
- (void)setAlign:(NSString *)value;
@end

@interface DOMHTMLHRElement : DOMHTMLElement
- (NSString *)align;
- (void)setAlign:(NSString *)value;
- (BOOL)noShade;
- (void)setNoShade:(BOOL)value;
- (NSString *)size;
- (void)setSize:(NSString *)value;
- (NSString *)width;
- (void)setWidth:(NSString *)value;
@end

@interface DOMHTMLHtmlElement : DOMHTMLElement
- (NSString *)version;
- (void)setVersion:(NSString *)value;
@end

@interface DOMHTMLIFrameElement : DOMHTMLElement
- (NSString *)align;
- (void)setAlign:(NSString *)value;
- (NSString *)frameBorder;
- (void)setFrameBorder:(NSString *)value;
- (NSString *)height;
- (void)setHeight:(NSString *)value;
- (NSString *)longDesc;
- (void)setLongDesc:(NSString *)value;
- (NSString *)marginHeight;
- (void)setMarginHeight:(NSString *)value;
- (NSString *)marginWidth;
- (void)setMarginWidth:(NSString *)value;
- (NSString *)name;
- (void)setName:(NSString *)value;
- (NSString *)scrolling;
- (void)setScrolling:(NSString *)value;
- (NSString *)src;
- (void)setSrc:(NSString *)value;
- (NSString *)width;
- (void)setWidth:(NSString *)value;
- (DOMDocument *)contentDocument;
- (DOMAbstractView *)contentWindow;
- (WebFrame *)contentFrame;
@end

@interface DOMHTMLImageElement : DOMHTMLElement
- (NSString *)name;
- (void)setName:(NSString *)value;
- (NSString *)align;
- (void)setAlign:(NSString *)value;
- (NSString *)alt;
- (void)setAlt:(NSString *)value;
- (NSString *)border;
- (void)setBorder:(NSString *)value;
- (int)height;
- (void)setHeight:(int)value;
- (int)hspace;
- (void)setHspace:(int)value;
- (BOOL)isMap;
- (void)setIsMap:(BOOL)value;
- (NSString *)longDesc;
- (void)setLongDesc:(NSString *)value;
- (NSString *)src;
- (void)setSrc:(NSString *)value;
- (NSString *)useMap;
- (void)setUseMap:(NSString *)value;
- (int)vspace;
- (void)setVspace:(int)value;
- (int)width;
- (void)setWidth:(int)value;
- (BOOL)complete;
- (NSString *)lowsrc;
- (void)setLowsrc:(NSString *)value;
- (int)naturalHeight;
- (int)naturalWidth;
- (int)x;
- (int)y;
- (NSString *)altDisplayString;
- (NSURL *)absoluteImageURL;
@end

@interface DOMHTMLInputElement : DOMHTMLElement
- (NSString *)accept;
- (void)setAccept:(NSString *)value;
- (NSString *)alt;
- (void)setAlt:(NSString *)value;
- (BOOL)autofocus;
- (void)setAutofocus:(BOOL)value;
- (BOOL)defaultChecked;
- (void)setDefaultChecked:(BOOL)value;
- (BOOL)checked;
- (void)setChecked:(BOOL)value;
- (BOOL)disabled;
- (void)setDisabled:(BOOL)value;
- (DOMHTMLFormElement *)form;
- (DOMFileList *)files;
- (void)setFiles:(DOMFileList *)value;
- (BOOL)indeterminate;
- (void)setIndeterminate:(BOOL)value;
- (int)maxLength;
- (void)setMaxLength:(int)value;
- (BOOL)multiple;
- (void)setMultiple:(BOOL)value;
- (NSString *)name;
- (void)setName:(NSString *)value;
- (BOOL)readOnly;
- (void)setReadOnly:(BOOL)value;
- (NSString *)size;
- (void)setSize:(NSString *)value;
- (NSString *)src;
- (void)setSrc:(NSString *)value;
- (NSString *)type;
- (void)setType:(NSString *)value;
- (NSString *)defaultValue;
- (void)setDefaultValue:(NSString *)value;
- (NSString *)value;
- (void)setValue:(NSString *)value;
- (BOOL)willValidate;
- (int)selectionStart;
- (void)setSelectionStart:(int)value;
- (int)selectionEnd;
- (void)setSelectionEnd:(int)value;
- (NSString *)align;
- (void)setAlign:(NSString *)value;
- (NSString *)useMap;
- (void)setUseMap:(NSString *)value;
- (NSString *)accessKey;
- (void)setAccessKey:(NSString *)value;
- (NSString *)altDisplayString;
- (NSURL *)absoluteImageURL;
- (void)select;
- (void)setSelectionRange:(int)start end:(int)end;
- (void)click;
@end

@interface DOMHTMLLabelElement : DOMHTMLElement
- (DOMHTMLFormElement *)form;
- (NSString *)htmlFor;
- (void)setHtmlFor:(NSString *)value;
- (NSString *)accessKey;
- (void)setAccessKey:(NSString *)value;
@end

@interface DOMHTMLLegendElement : DOMHTMLElement
- (DOMHTMLFormElement *)form;
- (NSString *)align;
- (void)setAlign:(NSString *)value;
- (NSString *)accessKey;
- (void)setAccessKey:(NSString *)value;
@end

@interface DOMHTMLLIElement : DOMHTMLElement
- (NSString *)type;
- (void)setType:(NSString *)value;
- (int)value;
- (void)setValue:(int)value;
@end

@interface DOMHTMLLinkElement : DOMHTMLElement
- (BOOL)disabled;
- (void)setDisabled:(BOOL)value;
- (NSString *)charset;
- (void)setCharset:(NSString *)value;
- (NSString *)href;
- (void)setHref:(NSString *)value;
- (NSString *)hreflang;
- (void)setHreflang:(NSString *)value;
- (NSString *)media;
- (void)setMedia:(NSString *)value;
- (NSString *)rel;
- (void)setRel:(NSString *)value;
- (NSString *)rev;
- (void)setRev:(NSString *)value;
- (NSString *)target;
- (void)setTarget:(NSString *)value;
- (NSString *)type;
- (void)setType:(NSString *)value;
- (DOMStyleSheet *)sheet;
- (NSURL *)absoluteLinkURL;
@end

@interface DOMHTMLMapElement : DOMHTMLElement
- (DOMHTMLCollection *)areas;
- (NSString *)name;
- (void)setName:(NSString *)value;
@end

@interface DOMHTMLMarqueeElement : DOMHTMLElement
- (void)start;
- (void)stop;
@end

@interface DOMHTMLMenuElement : DOMHTMLElement
- (BOOL)compact;
- (void)setCompact:(BOOL)value;
@end

@interface DOMHTMLMetaElement : DOMHTMLElement
- (NSString *)content;
- (void)setContent:(NSString *)value;
- (NSString *)httpEquiv;
- (void)setHttpEquiv:(NSString *)value;
- (NSString *)name;
- (void)setName:(NSString *)value;
- (NSString *)scheme;
- (void)setScheme:(NSString *)value;
@end

@interface DOMHTMLModElement : DOMHTMLElement
- (NSString *)cite;
- (void)setCite:(NSString *)value;
- (NSString *)dateTime;
- (void)setDateTime:(NSString *)value;
@end

@interface DOMHTMLObjectElement : DOMHTMLElement
- (DOMHTMLFormElement *)form;
- (NSString *)code;
- (void)setCode:(NSString *)value;
- (NSString *)align;
- (void)setAlign:(NSString *)value;
- (NSString *)archive;
- (void)setArchive:(NSString *)value;
- (NSString *)border;
- (void)setBorder:(NSString *)value;
- (NSString *)codeBase;
- (void)setCodeBase:(NSString *)value;
- (NSString *)codeType;
- (void)setCodeType:(NSString *)value;
- (NSString *)data;
- (void)setData:(NSString *)value;
- (BOOL)declare;
- (void)setDeclare:(BOOL)value;
- (NSString *)height;
- (void)setHeight:(NSString *)value;
- (int)hspace;
- (void)setHspace:(int)value;
- (NSString *)name;
- (void)setName:(NSString *)value;
- (NSString *)standby;
- (void)setStandby:(NSString *)value;
- (NSString *)type;
- (void)setType:(NSString *)value;
- (NSString *)useMap;
- (void)setUseMap:(NSString *)value;
- (int)vspace;
- (void)setVspace:(int)value;
- (NSString *)width;
- (void)setWidth:(NSString *)value;
- (DOMDocument *)contentDocument;
- (NSURL *)absoluteImageURL;
- (WebFrame *)contentFrame;
@end

@interface DOMHTMLOListElement : DOMHTMLElement
- (BOOL)compact;
- (void)setCompact:(BOOL)value;
- (int)start;
- (void)setStart:(int)value;
- (NSString *)type;
- (void)setType:(NSString *)value;
@end

@interface DOMHTMLOptGroupElement : DOMHTMLElement
- (BOOL)disabled;
- (void)setDisabled:(BOOL)value;
- (NSString *)label;
- (void)setLabel:(NSString *)value;
@end

@interface DOMHTMLOptionElement : DOMHTMLElement
- (BOOL)disabled;
- (void)setDisabled:(BOOL)value;
- (DOMHTMLFormElement *)form;
- (NSString *)label;
- (void)setLabel:(NSString *)value;
- (BOOL)defaultSelected;
- (void)setDefaultSelected:(BOOL)value;
- (BOOL)selected;
- (void)setSelected:(BOOL)value;
- (NSString *)value;
- (void)setValue:(NSString *)value;
- (NSString *)text;
- (int)index;
@end

@interface DOMHTMLOptionsCollection : DOMObject
- (int)selectedIndex;
- (void)setSelectedIndex:(int)value;
- (unsigned)length;
- (void)setLength:(unsigned)value;
- (DOMNode *)namedItem:(NSString *)name;
- (void)add:(DOMHTMLOptionElement *)option index:(unsigned)index;
- (void)remove:(unsigned)index;
- (DOMNode *)item:(unsigned)index;
@end

@interface DOMHTMLParagraphElement : DOMHTMLElement
- (NSString *)align;
- (void)setAlign:(NSString *)value;
@end

@interface DOMHTMLParamElement : DOMHTMLElement
- (NSString *)name;
- (void)setName:(NSString *)value;
- (NSString *)type;
- (void)setType:(NSString *)value;
- (NSString *)value;
- (void)setValue:(NSString *)value;
- (NSString *)valueType;
- (void)setValueType:(NSString *)value;
@end

@interface DOMHTMLPreElement : DOMHTMLElement
- (int)width;
- (void)setWidth:(int)value;
- (BOOL)wrap;
- (void)setWrap:(BOOL)value;
@end

@interface DOMHTMLQuoteElement : DOMHTMLElement
- (NSString *)cite;
- (void)setCite:(NSString *)value;
@end

@interface DOMHTMLScriptElement : DOMHTMLElement
- (NSString *)text;
- (void)setText:(NSString *)value;
- (NSString *)htmlFor;
- (void)setHtmlFor:(NSString *)value;
- (NSString *)event;
- (void)setEvent:(NSString *)value;
- (NSString *)charset;
- (void)setCharset:(NSString *)value;
- (BOOL)defer;
- (void)setDefer:(BOOL)value;
- (NSString *)src;
- (void)setSrc:(NSString *)value;
- (NSString *)type;
- (void)setType:(NSString *)value;
@end

@interface DOMHTMLSelectElement : DOMHTMLElement
- (BOOL)autofocus;
- (void)setAutofocus:(BOOL)value;
- (BOOL)disabled;
- (void)setDisabled:(BOOL)value;
- (DOMHTMLFormElement *)form;
- (BOOL)multiple;
- (void)setMultiple:(BOOL)value;
- (NSString *)name;
- (void)setName:(NSString *)value;
- (int)size;
- (void)setSize:(int)value;
- (NSString *)type;
- (DOMHTMLOptionsCollection *)options;
- (int)length;
- (int)selectedIndex;
- (void)setSelectedIndex:(int)value;
- (NSString *)value;
- (void)setValue:(NSString *)value;
- (BOOL)willValidate;
- (DOMNode *)item:(unsigned)index;
- (DOMNode *)namedItem:(NSString *)name;
- (void)add:(DOMHTMLElement *)element before:(DOMHTMLElement *)before;
- (void)remove:(int)index;
- (void)add:(DOMHTMLElement *)element :(DOMHTMLElement *)before;
@end

@interface DOMHTMLStyleElement : DOMHTMLElement
- (BOOL)disabled;
- (void)setDisabled:(BOOL)value;
- (NSString *)media;
- (void)setMedia:(NSString *)value;
- (NSString *)type;
- (void)setType:(NSString *)value;
- (DOMStyleSheet *)sheet;
@end

@interface DOMHTMLTableCaptionElement : DOMHTMLElement
- (NSString *)align;
- (void)setAlign:(NSString *)value;
@end

@interface DOMHTMLTableCellElement : DOMHTMLElement
- (int)cellIndex;
- (NSString *)align;
- (void)setAlign:(NSString *)value;
- (NSString *)axis;
- (void)setAxis:(NSString *)value;
- (NSString *)bgColor;
- (void)setBgColor:(NSString *)value;
- (NSString *)ch;
- (void)setCh:(NSString *)value;
- (NSString *)chOff;
- (void)setChOff:(NSString *)value;
- (int)colSpan;
- (void)setColSpan:(int)value;
- (int)rowSpan;
- (void)setRowSpan:(int)value;
- (NSString *)headers;
- (void)setHeaders:(NSString *)value;
- (NSString *)height;
- (void)setHeight:(NSString *)value;
- (BOOL)noWrap;
- (void)setNoWrap:(BOOL)value;
- (NSString *)vAlign;
- (void)setVAlign:(NSString *)value;
- (NSString *)width;
- (void)setWidth:(NSString *)value;
- (NSString *)abbr;
- (void)setAbbr:(NSString *)value;
- (NSString *)scope;
- (void)setScope:(NSString *)value;
@end

@interface DOMHTMLTableColElement : DOMHTMLElement
- (NSString *)align;
- (void)setAlign:(NSString *)value;
- (NSString *)ch;
- (void)setCh:(NSString *)value;
- (NSString *)chOff;
- (void)setChOff:(NSString *)value;
- (int)span;
- (void)setSpan:(int)value;
- (NSString *)vAlign;
- (void)setVAlign:(NSString *)value;
- (NSString *)width;
- (void)setWidth:(NSString *)value;
@end

@interface DOMHTMLTableElement : DOMHTMLElement
- (DOMHTMLTableCaptionElement *)caption;
- (void)setCaption:(DOMHTMLTableCaptionElement *)value;
- (DOMHTMLTableSectionElement *)tHead;
- (void)setTHead:(DOMHTMLTableSectionElement *)value;
- (DOMHTMLTableSectionElement *)tFoot;
- (void)setTFoot:(DOMHTMLTableSectionElement *)value;
- (DOMHTMLCollection *)rows;
- (DOMHTMLCollection *)tBodies;
- (NSString *)align;
- (void)setAlign:(NSString *)value;
- (NSString *)bgColor;
- (void)setBgColor:(NSString *)value;
- (NSString *)border;
- (void)setBorder:(NSString *)value;
- (NSString *)cellPadding;
- (void)setCellPadding:(NSString *)value;
- (NSString *)cellSpacing;
- (void)setCellSpacing:(NSString *)value;
- (NSString *)frameBorders;
- (void)setFrameBorders:(NSString *)value;
- (NSString *)rules;
- (void)setRules:(NSString *)value;
- (NSString *)summary;
- (void)setSummary:(NSString *)value;
- (NSString *)width;
- (void)setWidth:(NSString *)value;
- (DOMHTMLElement *)createTHead;
- (void)deleteTHead;
- (DOMHTMLElement *)createTFoot;
- (void)deleteTFoot;
- (DOMHTMLElement *)createCaption;
- (void)deleteCaption;
- (DOMHTMLElement *)insertRow:(int)index;
- (void)deleteRow:(int)index;
@end

@interface DOMHTMLTableRowElement : DOMHTMLElement
- (int)rowIndex;
- (int)sectionRowIndex;
- (DOMHTMLCollection *)cells;
- (NSString *)align;
- (void)setAlign:(NSString *)value;
- (NSString *)bgColor;
- (void)setBgColor:(NSString *)value;
- (NSString *)ch;
- (void)setCh:(NSString *)value;
- (NSString *)chOff;
- (void)setChOff:(NSString *)value;
- (NSString *)vAlign;
- (void)setVAlign:(NSString *)value;
- (DOMHTMLElement *)insertCell:(int)index;
- (void)deleteCell:(int)index;
@end

@interface DOMHTMLTableSectionElement : DOMHTMLElement
- (NSString *)align;
- (void)setAlign:(NSString *)value;
- (NSString *)ch;
- (void)setCh:(NSString *)value;
- (NSString *)chOff;
- (void)setChOff:(NSString *)value;
- (NSString *)vAlign;
- (void)setVAlign:(NSString *)value;
- (DOMHTMLCollection *)rows;
- (DOMHTMLElement *)insertRow:(int)index;
- (void)deleteRow:(int)index;
@end

@interface DOMHTMLTextAreaElement : DOMHTMLElement
- (BOOL)autofocus;
- (void)setAutofocus:(BOOL)value;
- (BOOL)disabled;
- (void)setDisabled:(BOOL)value;
- (DOMHTMLFormElement *)form;
- (NSString *)name;
- (void)setName:(NSString *)value;
- (BOOL)readOnly;
- (void)setReadOnly:(BOOL)value;
- (int)rows;
- (void)setRows:(int)value;
- (int)cols;
- (void)setCols:(int)value;
- (NSString *)type;
- (NSString *)defaultValue;
- (void)setDefaultValue:(NSString *)value;
- (NSString *)value;
- (void)setValue:(NSString *)value;
- (BOOL)willValidate;
- (int)selectionStart;
- (void)setSelectionStart:(int)value;
- (int)selectionEnd;
- (void)setSelectionEnd:(int)value;
- (NSString *)accessKey;
- (void)setAccessKey:(NSString *)value;
- (void)select;
- (void)setSelectionRange:(int)start end:(int)end;
@end

@interface DOMHTMLTitleElement : DOMHTMLElement
- (NSString *)text;
- (void)setText:(NSString *)value;
@end

@interface DOMHTMLUListElement : DOMHTMLElement
- (BOOL)compact;
- (void)setCompact:(BOOL)value;
- (NSString *)type;
- (void)setType:(NSString *)value;
@end
