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

// Objective-C values to and from the wire form of WKRValue.h (without objects), and the small string and header
// helpers of the WKWebView messages. Compiled into the proxy (manual reference counting) and into
// the runner (ARC): no retain or release is written outside WKR_AUTORELEASE.

#import <Foundation/Foundation.h>
#include "WKRValue.h"
#import "WKRLegacyCoding.h"   // WKRReadString, WKRWriteString
// Header fields: u32 count, then (string name, string value) each.
void WKRWriteHeaderFields(WKRWriter *w, NSDictionary *fields);
NSDictionary *WKRReadHeaderFields(WKRReader *r);
// Objects that are not property-list-like values are written as WKR_VALUE_UNDEFINED.
void WKRWriteValue(WKRWriter *w, id value);
// nil for WKR_VALUE_UNDEFINED, for objects (WKR_VALUE_OBJECT, WKR_VALUE_REF) and for a malformed
// value (the reader is then failed).
id WKRReadValue(WKRReader *r);
