#import <AppKit/AppKit.h>

// Sidebar icons Console shows next to its report folders and files. They are system symbols, which
// are template images, so the source list tints them.
@implementation NSImage (CSKSidebarIcons)

+ (NSImage *)csk_sidebarGenericFolderIcon
{
	return [NSImage imageWithSystemSymbolName:@"folder" accessibilityDescription:@"Folder"];
}

+ (NSImage *)csk_sidebarGenericFileIcon
{
	return [NSImage imageWithSystemSymbolName:@"doc" accessibilityDescription:@"File"];
}

+ (NSImage *)csk_sidebarCrashReportIcon
{
	return [NSImage imageWithSystemSymbolName:@"exclamationmark.triangle" accessibilityDescription:@"Crash report"];
}

+ (NSImage *)csk_sidebarSpinReportIcon
{
	return [NSImage imageWithSystemSymbolName:@"hourglass" accessibilityDescription:@"Spin report"];
}

+ (NSImage *)csk_sidebarLogReportIcon
{
	return [NSImage imageWithSystemSymbolName:@"doc.text" accessibilityDescription:@"Log report"];
}

+ (NSImage *)csk_sidebarMiscReportIcon
{
	return [NSImage imageWithSystemSymbolName:@"stethoscope" accessibilityDescription:@"Diagnostic report"];
}

+ (NSImage *)csk_sidebarMacAnalyticsReportIcon
{
	return [NSImage imageWithSystemSymbolName:@"chart.bar" accessibilityDescription:@"Analytics report"];
}

@end

@implementation NSView (CSKLayout)

// Pins the view to its superview's edges. Cocotron does not solve Auto Layout constraints, so the
// same result is expressed with autoresizing, which it does honor.
- (void)csk_activateTiedConstraintsToSuperview
{
	NSView *superview = self.superview;
	if (superview == nil)
		return;
	self.translatesAutoresizingMaskIntoConstraints = YES;
	self.frame = superview.bounds;
	self.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
}

@end
