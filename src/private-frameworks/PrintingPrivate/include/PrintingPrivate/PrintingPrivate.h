/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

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

#ifndef _PrintingPrivate_H_
#define _PrintingPrivate_H_

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void *PMCreatePKPrinterInfoControllerPrivate(void *printer);
void *PMCreatePrinterInfoControllerPrivate(void *printer);
int32_t PMRemovePMPrinter(void *printer);

#ifdef __cplusplus
}
#endif

#ifdef __OBJC__
#import <AppKit/AppKit.h>

@interface PKQueueCreationController : NSWindowController
@end

@interface PMXPCSupport : NSObject
@end
#endif

#endif
