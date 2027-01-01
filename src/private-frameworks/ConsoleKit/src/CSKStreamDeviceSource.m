#import <ConsoleKit/CSKStreamSource.h>

@class CSKDevice;

// GUESS: private device stream source inferred from runtime lookup; PID type
// and live-streaming behavior are unmeasured on macOS.
@interface CSKStreamDeviceSource : NSObject <CSKStreamSource>
@property (readonly, strong) CSKDevice *device;
@property (readonly) pid_t PID;
- (instancetype)initWithDevice:(CSKDevice *)device PID:(pid_t)pid;
@end

@implementation CSKStreamDeviceSource

- (instancetype)initWithDevice:(CSKDevice *)device PID:(pid_t)pid
{
	self = [super init];
	if (self) {
		_device = device;
		_PID = pid;
	}
	return self;
}

// Darling has no live unified-log device stream to read, so return an empty list.
- (NSArray<CSKMessage *> *)loadMessagesWithLimit:(NSUInteger)limit error:(NSError **)error
{
	(void)limit;
	if (error)
		*error = nil;
	return @[];
}

@end
