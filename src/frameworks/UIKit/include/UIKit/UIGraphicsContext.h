/*
 * Copyright (c) 2011, The Iconfactory. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice,
 *    this list of conditions and the following disclaimer in the documentation
 *    and/or other materials provided with the distribution.
 *
 * 3. Neither the name of The Iconfactory nor the names of its contributors may
 *    be used to endorse or promote products derived from this software without
 *    specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND
 * ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
 * WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
 * DISCLAIMED. IN NO EVENT SHALL THE ICONFACTORY BE LIABLE FOR ANY DIRECT,
 * INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING,
 * BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
 * DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF
 * LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE
 * OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF
 * ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#pragma once
#include <CoreGraphics/CGContext.h>
#import <Foundation/Foundation.h>

CF_IMPLICIT_BRIDGING_ENABLED

#ifdef __cplusplus
extern "C" {
#endif
void UIGraphicsPushContext(CGContextRef _Nonnull context);
void UIGraphicsPopContext(void);
CGContextRef _Nullable UIGraphicsGetCurrentContext(void);
void UIRectFill(CGRect rect);
void UIRectFillUsingBlendMode(CGRect rect, CGBlendMode blendMode);
#ifdef __cplusplus
}
#endif

CF_IMPLICIT_BRIDGING_DISABLED

FOUNDATION_EXPORT void UIRectFrame(CGRect rect);
FOUNDATION_EXPORT void UIRectFrameUsingBlendMode(CGRect rect, CGBlendMode blendMode);
FOUNDATION_EXPORT void UIRectClip(CGRect rect);
FOUNDATION_EXPORT void UIGraphicsSetPDFContextURLForRect(NSURL * _Nonnull url, CGRect rect);
FOUNDATION_EXPORT void UIGraphicsAddPDFContextDestinationAtPoint(NSString * _Nonnull name, CGPoint point);
FOUNDATION_EXPORT void UIGraphicsSetPDFContextDestinationForRect(NSString * _Nonnull name, CGRect rect);
