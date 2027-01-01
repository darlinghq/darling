/*
 Copyright (C) 2026 Lubos Dolezel
 Darling is free software under the GNU GPL version 3 or later.
*/

#import <WebKit/WKBackForwardList.h>
#import <WebKit/WKBackForwardListItem.h>

@interface WKBackForwardList ()
- (void)_addItem:(WKBackForwardListItem *)item;
- (BOOL)_containsItem:(WKBackForwardListItem *)item;
- (void)_makeCurrentItem:(WKBackForwardListItem *)item;
@end

@interface WKBackForwardListItem ()
- (instancetype)_initWithURL:(NSURL *)URL initialURL:(NSURL *)initialURL;
- (void)_setTitle:(NSString *)title;
- (void)_setURL:(NSURL *)URL;
@end
