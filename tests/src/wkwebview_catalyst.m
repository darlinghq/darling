// Copyright (C) 2026 Lubos Dolezel

#import <UIKit/UIInteraction.h>
#import <UIKit/UIScrollView.h>
#import <WebKit/WKWebView.h>
#import <objc/runtime.h>
#include <stdio.h>

@interface WKWebView (BackendSelection)
+ (void)_setBackendClass:(Class)backendClass;
@end

static int failures;

static void check(BOOL condition, const char *description)
{
	printf("%s: %s\n", condition ? "PASS" : "FAIL", description);
	if (!condition)
		failures++;
}

@interface Interaction : NSObject <UIInteraction>
@property (nonatomic, weak) UIView *view;
@end

@implementation Interaction
- (void)willMoveToView:(UIView *)view {}
- (void)didMoveToView:(UIView *)view { self.view = view; }
@end

@interface ScrollDelegate : NSObject <UIScrollViewDelegate>
@end

@implementation ScrollDelegate
@end

@interface LoadObserver : NSObject <WKNavigationDelegate>
@property (nonatomic) NSUInteger starts;
@property (nonatomic) NSUInteger failures;
@property (nonatomic) NSUInteger loadingChanges;
@property (nonatomic) NSUInteger URLChanges;
@property (nonatomic) NSUInteger progressChanges;
@end

@implementation LoadObserver
- (void)webView:(WKWebView *)webView didStartProvisionalNavigation:(WKNavigation *)navigation
{
	check(NSThread.isMainThread && webView.loading, "provisional navigation starts on the main thread while loading");
	self.starts++;
}

- (void)webView:(WKWebView *)webView didFailProvisionalNavigation:(WKNavigation *)navigation withError:(NSError *)error
{
	check(NSThread.isMainThread && !webView.loading, "provisional failure is delivered on the main thread after loading stops");
	check([error.domain isEqualToString:NSURLErrorDomain] && error.code == NSURLErrorCannotConnectToHost,
	      "unavailable navigation reports a connection failure");
	self.failures++;
}

- (void)webView:(WKWebView *)webView didCommitNavigation:(WKNavigation *)navigation
{
	check(NO, "an unavailable navigation must not commit");
}

- (void)observeValueForKeyPath:(NSString *)keyPath ofObject:(id)object change:(NSDictionary *)change context:(void *)context
{
	check(NSThread.isMainThread, "navigation KVO is delivered on the main thread");
	if ([keyPath isEqualToString:@"loading"])
		self.loadingChanges++;
	else if ([keyPath isEqualToString:@"URL"])
		self.URLChanges++;
	else if ([keyPath isEqualToString:@"estimatedProgress"])
		self.progressChanges++;
}
@end

int main(void)
{
	@autoreleasepool {
		[WKWebView _setBackendClass:NSClassFromString(@"WKUnavailableWebViewBackend")];
		check(class_getSuperclass(WKWebView.class) == UIView.class, "WKWebView directly subclasses UIView");
		UIView *plain = [[UIView alloc] initWithFrame:CGRectZero];
		check([plain.interactions isEqualToArray:@[]], "UIView starts with an empty interactions array");

		WKWebView *view = [[WKWebView alloc] initWithFrame:CGRectMake(0, 0, 120, 80)
							configuration:[WKWebViewConfiguration new]];
		check([view.interactions isEqualToArray:@[]], "WKWebView starts with an empty interactions array");
		Interaction *interaction = [Interaction new];
		[view addInteraction:interaction];
		check(view.interactions.count == 1 && view.interactions.firstObject == interaction && interaction.view == view,
		      "the view attaches an interaction and tells it where it moved");
		[view removeInteraction:interaction];
		check(view.interactions.count == 0 && !interaction.view, "removing the interaction detaches it");

		UIScrollView *scroll = view.scrollView;
		check([scroll isKindOfClass:UIScrollView.class] && scroll.superview == view,
		      "the view owns a UIKit scroll view");
		check(CGRectEqualToRect(scroll.frame, view.bounds), "the scroll view fills the initial bounds");
		check(!scroll.delegate && scroll.alwaysBounceVertical && scroll.bounces
		      && scroll.contentInsetAdjustmentBehavior == UIScrollViewContentInsetAdjustmentAlways,
		      "the scroll view starts with the values of a web view");
		check(![view respondsToSelector:@selector(goBack:)], "Mac Catalyst has no action methods");
		ScrollDelegate *scrollDelegate = [ScrollDelegate new];
		scroll.delegate = scrollDelegate;
		view.frame = CGRectMake(0, 0, 260, 145);
		[view layoutIfNeeded];
		check(view.scrollView == scroll && CGRectEqualToRect(scroll.frame, view.bounds),
		      "the same scroll view fills the resized bounds");
		check(scroll.delegate == scrollDelegate, "resizing preserves the scroll view delegate");

		LoadObserver *observer = [LoadObserver new];
		view.navigationDelegate = observer;
		NSArray<NSString *> *keys = @[@"loading", @"URL", @"estimatedProgress"];
		for (NSString *key in keys)
			[view addObserver:observer forKeyPath:key options:NSKeyValueObservingOptionNew context:NULL];
		WKNavigation *navigation = [view loadRequest:[NSURLRequest requestWithURL:[NSURL URLWithString:@"https://example.invalid/"]]];
		check(navigation != nil, "a load returns its navigation");
		NSDate *deadline = [NSDate dateWithTimeIntervalSinceNow:5];
		while (observer.failures == 0 && deadline.timeIntervalSinceNow > 0) {
			[[NSRunLoop mainRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.01]];
		}
		check(observer.starts == 1 && observer.failures == 1, "one start and one provisional failure");
		check(observer.loadingChanges == 2 && observer.URLChanges == 2 && observer.progressChanges == 2,
		      "load and failure each notify observers of loading, URL and progress");
		for (NSString *key in keys)
			[view removeObserver:observer forKeyPath:key];
	}
	return failures ? 1 : 0;
}
