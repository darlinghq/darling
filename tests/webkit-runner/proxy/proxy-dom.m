// Copyright (C) 2026 Lubos Dolezel
//
// The DOM classes and the subframes of the WebKit 1 API of a 32-bit process through the WebKit runner. The same
// source builds natively on macOS, against the system's WebKit:
//
//   clang -w -o proxy-dom proxy-dom.m -framework WebKit -framework AppKit
//
//   proxy-dom <check>...    checks: core html css range traversal events frames (or all)
//
// Prints a line per check and "PASS, 0 failures" at the end; the exit status is the number of failures.
//
// Written for manual reference counting and GCC (the ppc slice): no blocks, no literals, no properties.
#import <AppKit/AppKit.h>
#import <WebKit/WebView.h>
#import <WebKit/WebFrame.h>
#import <WebKit/WebArchive.h>
#import <WebKit/WebResource.h>
#import <WebKit/DOM.h>
#import <WebKit/WebDOMOperations.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

// Declared by Apple's WebView.h and WebFrame.h; Darling's headers leave them out.
@interface WebView (ProxyTestAPI)
- (DOMDocument *)mainFrameDocument;
- (WebScriptObject *)windowScriptObject;
- (DOMRange *)selectedDOMRange;
- (NSSelectionAffinity)selectionAffinity;
- (void)setSelectedDOMRange:(DOMRange *)range affinity:(NSSelectionAffinity)affinity;
- (void)setEditable:(BOOL)flag;
- (DOMCSSStyleDeclaration *)styleDeclarationWithText:(NSString *)text;
- (void)applyStyle:(DOMCSSStyleDeclaration *)style;
- (void)setTypingStyle:(DOMCSSStyleDeclaration *)style;
- (DOMCSSStyleDeclaration *)typingStyle;
- (void)replaceSelectionWithText:(NSString *)text;
- (void)replaceSelectionWithMarkupString:(NSString *)markupString;
- (void)replaceSelectionWithNode:(DOMNode *)node;
- (void)deleteSelection;
- (DOMCSSStyleDeclaration *)computedStyleForElement:(DOMElement *)element pseudoElement:(NSString *)pseudoElement;
@end
@interface WebFrame (ProxyTestAPI)
- (WebScriptObject *)windowObject;
- (DOMDocument *)DOMDocument;
@end

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL: %s (line %d)\n", #c, __LINE__); failures++; } \
	else printf("ok: %s\n", #c); } while (0)
#define IS(object, name) [(object) isKindOfClass:[name class]]

static NSString* const kPage = @"<!DOCTYPE html><html><head><title>DOM</title>"
	"<style>p{color:rgb(1,2,3);margin:4px} @media screen{b{color:red}}</style></head><body style='margin:0'>"
	"<div id='box' class='c' style='width:120px;height:40px' data-x='1'>one<b>two</b><!--note--></div>"
	"<p id='para'>para</p><p>second</p>"
	"<a id='link' name='anchor' href='http://example.com/a?b=c#d'>link</a>"
	"<form id='form' name='f' action='http://example.com/submit'><input id='text' name='t' value='v' maxlength='7'>"
	"<input id='check' type='checkbox' name='k'><textarea id='area' rows='3'>area</textarea>"
	"<select id='select' name='s'><option value='1'>A</option><option value='2' selected>B</option></select></form>"
	"<table id='table'><tbody><tr><td>x</td><td>y</td></tr></tbody></table></body></html>";

static NSString* const kFrames = @"<html><head><title>top</title></head><body>"
	"<iframe id='i' name='inner' src=\"data:text/html,<title>inner</title><p>sub</p>"
	"<script>var v=41; var seen=typeof client; if(window.client)client.note_('inner')</script>\"></iframe></body></html>";

@interface Listener : NSObject <DOMEventListener, DOMNodeFilter>
{
@public
	int calls, clearedSub, notes, finished;
	NSString* type;
	NSString* targetID;
	NSString* note;
	int clientX;
	BOOL prevent, mouse;
}
@end

@implementation Listener
- (void)handleEvent:(DOMEvent*)event
{
	calls++;
	[type release];
	type = [[event type] copy];
	[targetID release];
	targetID = [[(DOMElement*) [event target] getAttribute:@"id"] copy];
	mouse = IS(event, DOMMouseEvent);
	clientX = mouse ? [(DOMMouseEvent*) event clientX] : -1;
	if (prevent)
		[event preventDefault];
}
- (short)acceptNode:(DOMNode*)node
{
	return [node nodeType] == DOM_TEXT_NODE ? DOM_FILTER_ACCEPT : DOM_FILTER_SKIP;
}
+ (BOOL)isSelectorExcludedFromWebScript:(SEL)selector
{
	return selector != @selector(note:);
}
- (void)note:(NSString*)text
{
	notes++;
	[note release];
	note = [text copy];
}
- (void)webView:(WebView*)sender didFinishLoadForFrame:(WebFrame*)frame
{
	if (frame == [sender mainFrame])
		finished++;
}
- (void)webView:(WebView*)sender didClearWindowObject:(WebScriptObject*)window forFrame:(WebFrame*)frame
{
	if (frame == [sender mainFrame])
		return;
	clearedSub++;
	[window setValue:self forKey:@"client"];
}
@end

static WebView* load(NSString* page, Listener* delegate)
{
	WebView* webView = [[WebView alloc] initWithFrame:NSMakeRect(0, 0, 320, 240) frameName:nil groupName:nil];
	NSDate* until = [NSDate dateWithTimeIntervalSinceNow:20];
	[webView setFrameLoadDelegate:(id) delegate];
	[[webView mainFrame] loadHTMLString:page baseURL:nil];
	while (delegate->finished == 0 && [until timeIntervalSinceNow] > 0) {
		NSAutoreleasePool* pool = [[NSAutoreleasePool alloc] init];
		[[NSRunLoop currentRunLoop] runMode:NSDefaultRunLoopMode beforeDate:[NSDate dateWithTimeIntervalSinceNow:0.05]];
		[pool release];
	}
	CHECK(delegate->finished == 1);
	return webView;
}

static DOMDocument* gDocument;
static WebView* gView;

static id byID(NSString* name)
{
	return [gDocument getElementById:name];
}

// The code of the DOM exception a message raises, 0 for none, -1 for another exception.
#define CODE(statement) ({ int code_ = 0; \
	@try { statement; } \
	@catch (NSException* e) { \
		id value_ = [[e userInfo] objectForKey:[e name]]; \
		code_ = [[e name] isEqualToString:DOMException] ? (value_ ? [value_ intValue] : -2) : -1; } \
	code_; })

static void checkCore(void)
{
	DOMElement* box = byID(@"box");
	DOMNamedNodeMap* attributes = [box attributes];
	DOMAttr* attribute = [box getAttributeNode:@"class"];
	DOMText* text = (DOMText*) [box firstChild];
	DOMElement* made;
	DOMDocumentFragment* fragment;
	DOMNode* copy;

	CHECK(IS(gDocument, DOMHTMLDocument) && IS(box, DOMHTMLDivElement) && [gDocument nodeType] == DOM_DOCUMENT_NODE);
	CHECK(IS([gDocument doctype], DOMDocumentType) && [[[gDocument doctype] name] isEqualToString:@"html"]);
	CHECK([gDocument documentElement] == [box ownerDocument].documentElement && box == byID(@"box"));
	CHECK(IS(attributes, DOMNamedNodeMap) && [attributes length] == 4);
	CHECK([[[attributes getNamedItem:@"data-x"] nodeValue] isEqualToString:@"1"]);
	CHECK(IS(attribute, DOMAttr) && [[attribute value] isEqualToString:@"c"] && [attribute ownerElement] == box);
	CHECK([[box getAttribute:@"nothing"] length] == 0 && ![box hasAttribute:@"nothing"] && [box hasAttributes]);
	CHECK(IS(text, DOMText) && [[text data] isEqualToString:@"one"] && [text length] == 3);
	CHECK([[text substringData:1 length:2] isEqualToString:@"ne"]);
	[text appendData:@"!"];
	[text insertData:0 data:@"("];
	CHECK([[text data] isEqualToString:@"(one!"]);
	[text setData:@"one"];
	CHECK(IS([box lastChild], DOMComment) && [[box lastChild] previousSibling] == [text nextSibling]);
	CHECK([[box childNodes] length] == 3 && [[box childNodes] item:1] == [text nextSibling]);

	made = [gDocument createElement:@"em"];
	[made setAttribute:@"title" value:@"t"];
	[made appendChild:[gDocument createTextNode:@"three"]];
	CHECK([box insertBefore:made refChild:[box lastChild]] == made && [made parentNode] == box);
	CHECK([[box textContent] isEqualToString:@"onetwothree"] && [box contains:made] && ![made contains:box]);
	copy = [made cloneNode:YES];
	CHECK([copy isEqualNode:made] && ![copy isSameNode:made] && [copy parentNode] == nil);
	CHECK([box compareDocumentPosition:made] == (DOM_DOCUMENT_POSITION_CONTAINED_BY | DOM_DOCUMENT_POSITION_FOLLOWING));
	fragment = [gDocument createDocumentFragment];
	[fragment appendChild:copy];
	[box appendChild:fragment];
	CHECK([box lastChild] == copy && [[fragment childNodes] length] == 0);
	[box removeChild:copy];
	[box removeChild:made];
	CHECK([[box querySelectorAll:@"b, em"] length] == 1);
	CHECK([[gDocument getElementsByTagName:@"p"] length] == 2 && [[gDocument getElementsByClassName:@"c"] length] == 1);
	CHECK([[gDocument implementation] hasFeature:@"XML" version:@"1.0"]);
	CHECK(IS([gDocument defaultView], DOMAbstractView) && [[gDocument defaultView] document] == gDocument);
	CHECK([gView windowScriptObject] == [gDocument defaultView]);

	CHECK([box offsetWidth] == 120 && [box clientHeight] == 40 && [box offsetParent] != nil);
	CHECK(NSEqualRects([box boundingBox], NSMakeRect(0, 0, 120, 40)));
	CHECK([[box lineBoxRects] count] == 0 || IS([[box lineBoxRects] objectAtIndex:0], NSValue));

	CHECK(CODE([box appendChild:[gDocument documentElement]]) == DOM_HIERARCHY_REQUEST_ERR);
	CHECK(CODE([box removeChild:gDocument]) == DOM_NOT_FOUND_ERR);
	CHECK(CODE([gDocument createElement:@"1 2"]) == DOM_INVALID_CHARACTER_ERR);
	CHECK(IS([box webArchive], WebArchive) && [[[box webArchive] mainResource] data] != nil);
	CHECK([[[gDocument URLWithAttributeString:@" http://example.com/x "] absoluteString] isEqualToString:@"http://example.com/x"]);
	CHECK([gDocument copy] == gDocument);
}

static void checkHTML(void)
{
	DOMHTMLAnchorElement* link = byID(@"link");
	DOMHTMLFormElement* form = byID(@"form");
	DOMHTMLInputElement* text = byID(@"text");
	DOMHTMLInputElement* check = byID(@"check");
	DOMHTMLSelectElement* select = byID(@"select");
	DOMHTMLTableElement* table = byID(@"table");
	DOMHTMLTableRowElement* row;
	DOMHTMLOptionElement* option;

	CHECK(IS(link, DOMHTMLAnchorElement) && [[link href] isEqualToString:@"http://example.com/a?b=c#d"]);
	CHECK([[[link absoluteLinkURL] host] isEqualToString:@"example.com"] && [[link hostname] isEqualToString:@"example.com"]);
	CHECK([[link search] isEqualToString:@"?b=c"] && [[link name] isEqualToString:@"anchor"] && [[link text] isEqualToString:@"link"]);
	CHECK(IS([(DOMHTMLDocument*) gDocument links], DOMHTMLCollection) && [[(DOMHTMLDocument*) gDocument links] length] == 1);
	CHECK([[(DOMHTMLDocument*) gDocument forms] namedItem:@"f"] == form);

	CHECK([[form elements] length] == 4 && [form length] == 4 && [[form action] isEqualToString:@"http://example.com/submit"]);
	CHECK([[text value] isEqualToString:@"v"] && [text maxLength] == 7 && [text form] == form && ![text disabled]);
	[text setValue:@"new"];
	[text setDisabled:YES];
	CHECK([[text value] isEqualToString:@"new"] && [[text defaultValue] isEqualToString:@"v"] && [text disabled]);
	[text setDisabled:NO];
	CHECK(![check checked] && [[check type] isEqualToString:@"checkbox"]);
	[check setChecked:YES];
	CHECK([check checked] && ![check defaultChecked]);
	CHECK([[(DOMHTMLTextAreaElement*) byID(@"area") value] isEqualToString:@"area"] && [(DOMHTMLTextAreaElement*) byID(@"area") rows] == 3);
	[form reset];
	CHECK([[text value] isEqualToString:@"v"] && ![check checked]);

	CHECK([select selectedIndex] == 1 && [[select value] isEqualToString:@"2"] && [select length] == 2);
	option = (DOMHTMLOptionElement*) [[select options] item:0];
	CHECK(IS(option, DOMHTMLOptionElement) && [[option text] isEqualToString:@"A"] && ![option selected] && [option index] == 0);
	[select setSelectedIndex:0];
	CHECK([option selected]);

	CHECK([[table rows] length] == 1 && [[table tBodies] length] == 1 && [table caption] == nil);
	row = (DOMHTMLTableRowElement*) [table insertRow:1];
	CHECK(IS(row, DOMHTMLTableRowElement) && [row rowIndex] == 1);
	CHECK(IS([row insertCell:0], DOMHTMLTableCellElement) && [[row cells] length] == 1);
	[table deleteRow:1];
	CHECK([[table rows] length] == 1);

	[(DOMHTMLElement*) byID(@"para") setInnerHTML:@"<i>new</i>"];
	CHECK([[(DOMHTMLElement*) byID(@"para") innerText] isEqualToString:@"new"]);
	CHECK([[(DOMHTMLElement*) byID(@"para") outerHTML] isEqualToString:@"<p id=\"para\"><i>new</i></p>"]);
	CHECK([[(DOMHTMLElement*) [gDocument body] idName] length] == 0 && [[(DOMHTMLDocument*) gDocument title] isEqualToString:@"DOM"]);
}

static void checkCSS(void)
{
	DOMHTMLElement* box = byID(@"box");
	DOMCSSStyleSheet* sheet = (DOMCSSStyleSheet*) [[gDocument styleSheets] item:0];
	DOMCSSRuleList* rules = [sheet cssRules];
	DOMCSSStyleRule* rule = (DOMCSSStyleRule*) [rules item:0];
	DOMCSSStyleDeclaration* style = [box style];
	DOMCSSStyleDeclaration* computed;
	DOMCSSPrimitiveValue* value;
	NSColor* colour;

	CHECK([[gDocument styleSheets] length] == 1 && IS(sheet, DOMCSSStyleSheet) && [rules length] == 2);
	CHECK(IS(rule, DOMCSSStyleRule) && [rule type] == DOM_STYLE_RULE && [[rule selectorText] isEqualToString:@"p"]);
	CHECK(IS([rules item:1], DOMCSSMediaRule) && [[(DOMCSSMediaRule*) [rules item:1] cssRules] length] == 1);
	CHECK([[(DOMCSSMediaRule*) [rules item:1] media] length] == 1);
	CHECK([[style getPropertyValue:@"width"] isEqualToString:@"120px"] && [style length] == 2);
	[style setProperty:@"height" value:@"60px" priority:@""];
	CHECK([box offsetHeight] == 60 && [[style height] isEqualToString:@"60px"]);
	[style setHeight:@"40px"];
	CHECK([box offsetHeight] == 40);

	computed = [gDocument getComputedStyle:byID(@"para") pseudoElement:nil];
	CHECK([[computed getPropertyValue:@"color"] isEqualToString:@"rgb(1, 2, 3)"]);
	CHECK([[[gView computedStyleForElement:byID(@"para") pseudoElement:nil] getPropertyValue:@"margin-top"] isEqualToString:@"4px"]);
	value = (DOMCSSPrimitiveValue*) [computed getPropertyCSSValue:@"color"];
	CHECK(IS(value, DOMCSSPrimitiveValue) && [value primitiveType] == DOM_CSS_RGBCOLOR);
	colour = [[value getRGBColorValue] color];
	CHECK(colour != nil && fabs([colour blueComponent] - 3 / 255.0) < 0.002);
	CHECK([[[value getRGBColorValue] green] getFloatValue:DOM_CSS_NUMBER] == 2);
	value = (DOMCSSPrimitiveValue*) [computed getPropertyCSSValue:@"margin-top"];
	CHECK([value getFloatValue:DOM_CSS_PX] == 4);

	CHECK([sheet insertRule:@"p { color: rgb(9, 9, 9) }" index:2] == 2 && [rules length] == 3);
	CHECK([[computed getPropertyValue:@"color"] isEqualToString:@"rgb(9, 9, 9)"]);
	[sheet deleteRule:2];
	CHECK([rules length] == 2);
}

static void checkRange(void)
{
	DOMHTMLElement* box = byID(@"box");
	DOMRange* range = [gDocument createRange];
	DOMRange* other;

	[range selectNodeContents:box];
	CHECK(IS(range, DOMRange) && [range startContainer] == box && [range startOffset] == 0 && [range endOffset] == 3);
	CHECK([[range toString] isEqualToString:@"onetwo"] && ![range collapsed]);
	CHECK([[range markupString] rangeOfString:@"<b>two</b>"].location != NSNotFound || [[range markupString] rangeOfString:@">two</b>"].location != NSNotFound);
	other = [range cloneRange];
	[other setStart:[box firstChild] offset:1];
	[other setEnd:[box firstChild] offset:2];
	CHECK([[other text] isEqualToString:@"n"] && other != range);
	CHECK([range compareBoundaryPoints:DOM_START_TO_START sourceRange:other] < 0 && [range intersectsNode:box]);
	CHECK(IS([range cloneContents], DOMDocumentFragment) && [[[range cloneContents] childNodes] length] == 3);
	CHECK(CODE([other setStart:[box firstChild] offset:99]) == DOM_INDEX_SIZE_ERR);

	[gView setSelectedDOMRange:other affinity:NSSelectionAffinityDownstream];
	CHECK([[[gView selectedDOMRange] toString] isEqualToString:@"n"]);
	CHECK([gView selectionAffinity] == NSSelectionAffinityDownstream);
	// editing it
	[gView setEditable:YES];
	[gView replaceSelectionWithText:@"-text-"];
	CHECK([[[box firstChild] nodeValue] isEqualToString:@"o-text-e"]);
	[range selectNodeContents:[box querySelector:@"b"]];
	[gView setSelectedDOMRange:range affinity:NSSelectionAffinityDownstream];
	[gView applyStyle:[gView styleDeclarationWithText:@"color: rgb(7, 8, 9)"]];
	CHECK([[box innerHTML] rangeOfString:@"rgb(7, 8, 9)"].location != NSNotFound || [[box innerHTML] rangeOfString:@"#070809"].location != NSNotFound);
	[gView replaceSelectionWithMarkupString:@"<i>mark</i>"];
	CHECK([[box innerHTML] rangeOfString:@"mark</i>"].location != NSNotFound && [[box innerText] rangeOfString:@"two"].location == NSNotFound);
	[range selectNodeContents:byID(@"para")];
	[gView setSelectedDOMRange:range affinity:NSSelectionAffinityDownstream];
	[gView deleteSelection];
	CHECK([[(DOMHTMLElement*) byID(@"para") innerText] rangeOfString:@"para"].location == NSNotFound);
	[gView setTypingStyle:[gView styleDeclarationWithText:@"font-weight: bold"]];
	CHECK([[[gView typingStyle] cssText] rangeOfString:@"bold"].location != NSNotFound);
	[gView replaceSelectionWithNode:[gDocument createTextNode:@"node"]];
	CHECK([[[gDocument body] innerText] rangeOfString:@"node"].location != NSNotFound);
	[gView setEditable:NO];

	[gView setSelectedDOMRange:nil affinity:NSSelectionAffinityDownstream];
	CHECK([gView selectedDOMRange] == nil);
	[other collapse:YES];
	CHECK([other collapsed] && [[other toString] length] == 0);
	[range detach];
}

static void checkTraversal(void)
{
	DOMElement* box = byID(@"box");
	Listener* filter = [[Listener alloc] init];
	DOMNodeIterator* iterator = [gDocument createNodeIterator:box whatToShow:DOM_SHOW_ALL filter:filter expandEntityReferences:NO];
	DOMTreeWalker* walker = [gDocument createTreeWalker:box whatToShow:DOM_SHOW_ELEMENT filter:nil expandEntityReferences:NO];
	DOMXPathResult* result = [gDocument evaluate:@"//p" contextNode:gDocument resolver:nil type:DOM_ORDERED_NODE_SNAPSHOT_TYPE inResult:nil];

	CHECK([iterator root] == box && [iterator nextNode] == [box firstChild]);
	CHECK([[[iterator nextNode] nodeValue] isEqualToString:@"two"] && [iterator nextNode] == nil);
	CHECK([[[walker nextNode] nodeName] isEqualToString:@"B"] && [walker nextNode] == nil && [walker parentNode] == box);
	CHECK([result snapshotLength] == 2 && [result snapshotItem:0] == byID(@"para"));
	result = [gDocument evaluate:@"count(//p)" contextNode:gDocument resolver:nil type:DOM_NUMBER_TYPE inResult:nil];
	CHECK([result numberValue] == 2);
	[iterator detach];
	[filter release];
}

static void checkEvents(void)
{
	Listener* listener = [[Listener alloc] init];
	DOMHTMLInputElement* check = byID(@"check");
	DOMElement* box = byID(@"box");
	DOMMouseEvent* event;

	[check addEventListener:@"click" listener:listener useCapture:NO];
	[check click];
	CHECK(listener->calls == 1 && [listener->type isEqualToString:@"click"] && [listener->targetID isEqualToString:@"check"]);
	CHECK([check checked]);
	listener->prevent = YES;
	[check click];
	CHECK(listener->calls == 2 && [check checked]);
	[check removeEventListener:@"click" listener:listener useCapture:NO];
	[check click];
	CHECK(listener->calls == 2 && ![check checked]);

	// from the document, for an event this program makes
	[(DOMNode*) gDocument addEventListener:@"mousedown" listener:listener useCapture:YES];
	event = (DOMMouseEvent*) [gDocument createEvent:@"MouseEvents"];
	CHECK(IS(event, DOMMouseEvent));
	[event initMouseEvent:@"mousedown" canBubble:YES cancelable:YES view:[gDocument defaultView] detail:1 screenX:1 screenY:2
		clientX:33 clientY:4 ctrlKey:NO altKey:NO shiftKey:YES metaKey:NO button:0 relatedTarget:nil];
	CHECK([event clientX] == 33 && [event shiftKey] && ![event altKey]);
	CHECK(![box dispatchEvent:event]);
	CHECK(listener->calls == 3 && listener->mouse && listener->clientX == 33 && [listener->targetID isEqualToString:@"box"]);
	[(DOMNode*) gDocument removeEventListener:@"mousedown" listener:listener useCapture:YES];

	// and by a script
	[box addEventListener:@"x" listener:listener useCapture:NO];
	[[gView windowScriptObject] evaluateWebScript:@"document.getElementById('box').dispatchEvent(new Event('x'))"];
	CHECK(listener->calls == 4 && [listener->type isEqualToString:@"x"] && !listener->mouse);
	[box removeEventListener:@"x" listener:listener useCapture:NO];
	[listener release];
}

static void checkFrames(void)
{
	Listener* delegate = [[Listener alloc] init];
	WebView* webView = load(kFrames, delegate);
	WebFrame* top = [webView mainFrame];
	WebFrame* inner = [[top childFrames] count] ? [[top childFrames] objectAtIndex:0] : nil;
	DOMDocument* document = [inner DOMDocument];
	DOMHTMLIFrameElement* element = (DOMHTMLIFrameElement*) [[top DOMDocument] getElementById:@"i"];
	WebScriptObject* window = [inner windowObject];

	CHECK(inner != nil && [[inner name] isEqualToString:@"inner"]);
	CHECK(delegate->clearedSub == 1);
	CHECK(delegate->notes == 1 && [delegate->note isEqualToString:@"inner"]);
	CHECK(document != nil && document != [top DOMDocument] && [document webFrame] == inner && [[top DOMDocument] webFrame] == top);
	CHECK([[(DOMHTMLDocument*) document title] isEqualToString:@"inner"]);
	CHECK([[[document querySelector:@"p"] textContent] isEqualToString:@"sub"]);
	CHECK(IS(element, DOMHTMLIFrameElement) && [element contentFrame] == inner && [element contentDocument] == document);
	CHECK(window != nil && window != [top windowObject] && [top windowObject] == [webView windowScriptObject]);
	CHECK([[window evaluateWebScript:@"v + 1"] intValue] == 42 && [[window valueForKey:@"v"] intValue] == 41);
	CHECK([[window valueForKey:@"seen"] isEqual:@"object"]);
	[window setValue:[NSNumber numberWithInt:7] forKey:@"w"];
	CHECK([[window evaluateWebScript:@"w * 2"] intValue] == 14);
	CHECK([[[webView windowScriptObject] evaluateWebScript:@"typeof v"] isEqual:@"undefined"]);

	// a frame a script takes away
	[[webView windowScriptObject] evaluateWebScript:@"document.getElementById('i').remove()"];
	CHECK([element contentFrame] == nil);
	[webView close];
	[webView release];
	[delegate release];
}

int main(int argc, char** argv)
{
	static const struct { const char* name; void (*run)(void); } checks[] = { { "core", checkCore }, { "html", checkHTML },
		{ "css", checkCSS }, { "range", checkRange }, { "traversal", checkTraversal }, { "events", checkEvents }, { "frames", checkFrames } };
	NSAutoreleasePool* pool = [[NSAutoreleasePool alloc] init];
	unsigned i;
	int a;

	setvbuf(stdout, NULL, _IOLBF, 0);
	[NSApplication sharedApplication];
	for (i = 0; i < sizeof(checks) / sizeof(checks[0]); i++) {
		NSAutoreleasePool* inner = [[NSAutoreleasePool alloc] init];
		Listener* delegate = [[Listener alloc] init];
		BOOL wanted = argc < 2;
		for (a = 1; a < argc; a++)
			wanted |= strcmp(argv[a], checks[i].name) == 0 || strcmp(argv[a], "all") == 0;
		if (wanted) {
			printf("== %s\n", checks[i].name);
			if (checks[i].run != checkFrames) {
				gView = load(kPage, delegate);
				gDocument = [gView mainFrameDocument];
			}
			@try {
				checks[i].run();
			}
			@catch (NSException* e) {
				printf("FAIL: exception %s\n", [[e description] UTF8String]);
				failures++;
			}
			if (checks[i].run != checkFrames) {
				[gView setFrameLoadDelegate:nil];
				[gView close];
				[gView release];
			}
		}
		[delegate release];
		[inner release];
	}
	printf("%s, %d failures\n", failures ? "FAIL" : "PASS", failures);
	[pool release];
	return failures;
}
