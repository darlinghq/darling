// CFLAGS: -framework CoreServices -framework CoreFoundation
/*
 * MDQuerySetDispatchQueue, declared in MDQuery.h (macOS 10.6): sets the queue on which a query delivers its results.
 * Xcode's IDEKit imports it, and a missing export stops the image from loading. Darling's MDQuery is a stub whose
 * MDQueryCreate returns NULL, so the call must be exported and must accept that NULL query and a real queue
 * without crashing.
 */
#include <CoreServices/CoreServices.h>
#include <dispatch/dispatch.h>
#include <stdio.h>

int main(void)
{
	dispatch_queue_t queue = dispatch_queue_create("mdquery-test", DISPATCH_QUEUE_SERIAL);
	MDQueryRef query = MDQueryCreate(NULL, CFSTR("kMDItemFSName == 'x'"), NULL, NULL);
	MDQuerySetDispatchQueue(query, queue);
	MDQuerySetDispatchQueue(query, NULL);
	dispatch_release(queue);
	printf("PASS: MDQuerySetDispatchQueue is exported and returns\n");
	return 0;
}
