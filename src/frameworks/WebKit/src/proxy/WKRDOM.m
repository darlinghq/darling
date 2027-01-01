/*
 Copyright (C) 2026 Lubos Dolezel
 Darling is free software under the GNU GPL version 3 or later.
*/

#import "WKRDOM.h"
#import <WebKit/DOM.h>
#import <WebKit/WebArchive.h>
#include <stdarg.h>

NSArray *WKRDOMArguments(unsigned count, ...)
{
    NSMutableArray *arguments = [NSMutableArray arrayWithCapacity:count];
    va_list list;
    va_start(list, count);
    while (count-- > 0) {
        id value = va_arg(list, id);
        if ([value isKindOfClass:[NSURL class]]) {
            value = [NSDictionary dictionaryWithObject:[value absoluteString] forKey:WKR_DOM_URL];
        }
        [arguments addObject:(value ? value : (id)[NSNull null])];
    }
    va_end(list);
    return arguments;
}

NSRect WKRDOMRect(id result)
{
    NSRect rect = NSZeroRect;
    if ([result isKindOfClass:[NSArray class]] && [result count] == 4) {
        rect.origin.x = [[result objectAtIndex:0] doubleValue];
        rect.origin.y = [[result objectAtIndex:1] doubleValue];
        rect.size.width = [[result objectAtIndex:2] doubleValue];
        rect.size.height = [[result objectAtIndex:3] doubleValue];
    }
    return rect;
}

static NSData *dataOf(NSDictionary *result, NSString *key)
{
    NSString *string = [result objectForKey:key];
    return [string dataUsingEncoding:NSISOLatin1StringEncoding];
}

// The results a script value has no form for, as the runner packs them.
static id unpackedResult(WebScriptObject *object, NSDictionary *result)
{
    NSString *name = [result objectForKey:WKR_DOM_EXCEPTION];
    NSArray *values;
    NSString *string;
    NSData *data;

    if (name != nil) {
        NSNumber *code = [result objectForKey:WKR_DOM_CODE];
        [[NSException exceptionWithName:name reason:[result objectForKey:WKR_DOM_REASON]
            userInfo:(code ? [NSDictionary dictionaryWithObject:[NSNumber numberWithInt:[code intValue]] forKey:name] : nil)] raise];
    }
    if ((string = [result objectForKey:WKR_DOM_URL]) != nil) {
        return [NSURL URLWithString:string];
    }
    if ((values = [result objectForKey:WKR_DOM_COLOR]) != nil && [values count] == 4) {
        return [NSColor colorWithCalibratedRed:[[values objectAtIndex:0] doubleValue] green:[[values objectAtIndex:1] doubleValue]
            blue:[[values objectAtIndex:2] doubleValue] alpha:[[values objectAtIndex:3] doubleValue]];
    }
    if ((values = [result objectForKey:WKR_DOM_RECTS]) != nil) {
        NSMutableArray *rects = [NSMutableArray array];
        NSUInteger i;
        for (i = 0; i < [values count]; i++) {
            [rects addObject:[NSValue valueWithRect:WKRDOMRect([values objectAtIndex:i])]];
        }
        return rects;
    }
    if ((values = [result objectForKey:WKR_DOM_FRAME]) != nil) {
        return WKRScriptFrame(object, values);
    }
    if ((data = dataOf(result, WKR_DOM_IMAGE)) != nil) {
        return [[[NSImage alloc] initWithData:data] autorelease];
    }
    if ((data = dataOf(result, WKR_DOM_ARCHIVE)) != nil) {
        return [[[WebArchive alloc] initWithData:data] autorelease];
    }
    return nil;
}

static id invoke(WebScriptObject *object, uint32_t operation, SEL selector, NSArray *arguments)
{
    id result = WKRScriptRequest(object, operation, NSStringFromSelector(selector), 0, arguments);
    if (result == [WebUndefined undefined]) {
        return nil;
    }
    return [result isKindOfClass:[NSDictionary class]] ? unpackedResult(object, result) : result;
}

id WKRDOMInvoke(WebScriptObject *object, SEL selector, NSArray *arguments)
{
    return invoke(object, WKR_SCRIPT_DOM_INVOKE, selector, arguments);
}

id WKRWebViewInvoke(WebView *webView, SEL selector, NSArray *arguments)
{
    return invoke([webView windowScriptObject], WKR_SCRIPT_VIEW_INVOKE, selector, arguments);
}
