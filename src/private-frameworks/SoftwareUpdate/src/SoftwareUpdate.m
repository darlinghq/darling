/*
	SoftwareUpdate.private

	Apple's private framework behind the software-update controller. Boot Camp
	Assistant links it, and binds one symbol: SUSoftwareUpdateController.

	The controller is what drives "check for updates" in a privileged tool: it
	checks, tells the caller what it found, and applies an update the caller hands
	it. Nothing here is updatable and no update catalogue is reachable, so checking
	completes immediately reporting no update available, which is the answer a
	build with nothing to update gives.
*/

#import <SoftwareUpdate/SoftwareUpdate.h>

@implementation SUSoftwareUpdateController

- (instancetype)initWithDelegate:(id)delegate localizedProductName:(NSString*)productName
{
	if ((self = [super init]))
	{
		_delegate = delegate;
		_localizedProductName = [productName copy];
	}
	return self;
}

- (void)dealloc
{
	NSString* productName = _localizedProductName;
	_localizedProductName = nil;
	_delegate = nil;
	[productName release];
	[super dealloc];
}

// SPI. GUESS: replyWhenDone: block signature is unverified; no-op rather than invoking with a guessed ABI.
- (void)initiateBackgroundScanIfNecessary:(BOOL)necessary replyWhenDone:(id)reply
{
	(void)necessary;
	(void)reply;
}

- (void)checkForUpdatesWithCompletion:(void (^)(id update))completion
{
	if (completion)
	{
		completion(nil);
	}
}

- (BOOL)applyUpdate:(id)update error:(NSError**)error
{
	(void)update;
	if (error)
	{
		*error = nil;
	}
	return NO;
}

@end
