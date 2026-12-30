/*
 Copyright (C) 2026 Lubos Dolezel
 Darling is free software under the GNU GPL version 3 or later.
*/

#import <UIKit/UIScrollView.h>
#include <stdint.h>

@interface WKRUIKitPageView : UIView
- (instancetype)initWithFrame:(CGRect)frame host:(UIView *)host;
@end

@interface WKRUIKitScrollView : UIScrollView
- (void)applyPageContentSize:(CGSize)size offset:(CGPoint)offset;
@end

@interface UIView (WKRUIKitHost)
- (uint32_t)_wkr_existingViewID;
- (void)_wkr_presentFrame:(CGImageRef)image scale:(CGFloat)scale;
@end

void WKRUIKitPresentFrame(UIView *host, CGImageRef image, CGFloat scale);
