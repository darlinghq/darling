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

// Foundation values of the legacy messages, in both ends. Only autoreleased objects are used, so
// that the file builds with manual reference counting (proxy) and with ARC (runner).

#import <Foundation/Foundation.h>
#include "WKRLegacyWire.h"

NSString *WKRReadString(WKRReader *r);
void WKRWriteString(WKRWriter *w, NSString *string);

// The runner does not read the body stream of a request WebKit is about to send.
// A request: string URL, string method, blob body, u32 header count, pairs of strings,
// u32 cache policy, f64 timeout. The fields of WKR_MSG_LOAD_REQUEST after the navigation ID.
void WKRWriteRequest(WKRWriter *w, NSURLRequest *request, BOOL readBodyStream);
// nil if the request has no URL (the fields are consumed all the same).
NSMutableURLRequest *WKRReadRequest(WKRReader *r);

// A response: string URL (null: no response), string MIME type, string encoding name,
// i64 expected length, i32 HTTP status (0 if not HTTP), u32 header count, pairs of strings.
void WKRWriteResponse(WKRWriter *w, NSURLResponse *response);
NSURLResponse *WKRReadResponse(WKRReader *r);

// The error of a failed load: string domain, i64 code, string description, string failing URL.
void WKRWriteError(WKRWriter *w, NSError *error);
NSError *WKRReadError(WKRReader *r);
