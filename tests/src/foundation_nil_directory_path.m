// Copyright (C) 2026 Lubos Dolezel
//
// -[NSFileManager createDirectoryAtPath:...] with a nil path fails with NSFileNoSuchFileError and does not raise, and
// NSStreamNetworkServiceTypeCallSignaling has the value of its CFStream sibling (black-box observation on macOS 26.7.3).
#import <Foundation/Foundation.h>
#include <stdio.h>

int main(void)
{
	int failures = 0;
	@autoreleasepool {
		NSString *path = nil;
		for (int intermediates = 0; intermediates < 2; intermediates++) {
			NSError *error = nil;
			BOOL created = [[NSFileManager defaultManager] createDirectoryAtPath:path
				withIntermediateDirectories:intermediates attributes:nil error:&error];
			if (created || ![[error domain] isEqualToString:NSCocoaErrorDomain] || [error code] != NSFileNoSuchFileError) {
				printf("FAIL: nil path, intermediates %d\n", intermediates);
				failures++;
			}
		}
		if (![NSStreamNetworkServiceTypeCallSignaling isEqualToString:@"kCFStreamNetworkServiceTypeCallSignaling"]) {
			printf("FAIL: NSStreamNetworkServiceTypeCallSignaling\n");
			failures++;
		}
	}
	printf(failures ? "FAILED\n" : "OK\n");
	return failures != 0;
}
