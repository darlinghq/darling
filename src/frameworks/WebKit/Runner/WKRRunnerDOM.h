/*
 Copyright (C) 2026 Lubos Dolezel
 Darling is free software under the GNU GPL version 3 or later.
*/

#import "WKRHostedView.h"

// Performs a method of a DOM object, for WKR_SCRIPT_DOM_INVOKE. WebUndefined if there is no such method.
id WKRRunnerInvokeDOM(WKRHostedView *view, id target, NSString *name, NSArray *arguments);
