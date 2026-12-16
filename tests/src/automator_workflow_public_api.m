// CFLAGS: -framework Foundation -framework AppKit -framework Automator
// Copyright (C) 2026 Darling developers
//
// The public AMWorkflow, AMWorkflowController and AMWorkflowView interface of the SDK's Automator headers:
// a new workflow has no file URL and no actions; loading a URL that holds no workflow returns nil and
// fills the error (the error argument is optional); writing to a path that cannot be written returns
// NO and fills the error; a controller holds a workflow and a view, and neither runs nor is paused
// without a workflow; a view holds its controller and an editable flag. Not yet run on macOS.
#import <Automator/Automator.h>
#include <stdio.h>

static int g_failures = 0;

#define CHECK(cond) do { \
	if (!(cond)) { \
		printf("FAIL %d: %s\n", __LINE__, #cond); \
		g_failures++; \
	} \
} while (0)

int main(void)
{
	@autoreleasepool {
		NSURL *missing = [NSURL fileURLWithPath:@"/nonexistent-darling-test/missing.workflow"];

		NSError *error = nil;
		CHECK([[[AMWorkflow alloc] initWithContentsOfURL:missing error:&error] autorelease] == nil);
		CHECK(error != nil);
		CHECK([[[AMWorkflow alloc] initWithContentsOfURL:missing error:NULL] autorelease] == nil);

		AMWorkflow *workflow = [[[AMWorkflow alloc] init] autorelease];
		CHECK(workflow != nil);
		CHECK([workflow fileURL] == nil);
		CHECK([[workflow actions] count] == 0);

		error = nil;
		CHECK(![workflow writeToURL:missing error:&error]);
		CHECK(error != nil);
		CHECK(![workflow writeToURL:missing error:NULL]);

		AMWorkflowController *controller = [[[AMWorkflowController alloc] init] autorelease];
		CHECK([controller workflow] == nil);
		CHECK(![controller isRunning]);
		CHECK(![controller isPaused]);
		[controller setWorkflow:workflow];
		CHECK([controller workflow] == workflow);

		AMWorkflowView *view = [[[AMWorkflowView alloc] initWithFrame:NSMakeRect(0, 0, 100, 100)] autorelease];
		[controller setWorkflowView:view];
		CHECK([controller workflowView] == view);
		[view setWorkflowController:controller];
		CHECK([view workflowController] == controller);
		[view setEditable:YES];
		CHECK([view isEditable]);
		[view setEditable:NO];
		CHECK(![view isEditable]);

		// Key-value coding reaches the accessors; nib outlets are connected this way.
		AMWorkflowController *kvcController = [[[AMWorkflowController alloc] init] autorelease];
		AMWorkflowView *kvcView = [[[AMWorkflowView alloc] initWithFrame:NSMakeRect(0, 0, 10, 10)] autorelease];
		[kvcController setValue:kvcView forKey:@"workflowView"];
		[kvcController setValue:workflow forKey:@"workflow"];
		CHECK([kvcController valueForKey:@"workflowView"] == kvcView);
		CHECK([kvcController valueForKey:@"workflow"] == workflow);
		[kvcView setValue:@YES forKey:@"editable"];
		CHECK([[kvcView valueForKey:@"editable"] boolValue]);
		[kvcView setValue:@NO forKey:@"editable"];
		CHECK(![[kvcView valueForKey:@"editable"] boolValue]);

		printf("%s\n", g_failures == 0 ? "PASS" : "FAIL");
		return g_failures == 0 ? 0 : 1;
	}
}
