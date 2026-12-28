// SPDX-License-Identifier: GPL-3.0-only
// A program with no +load of its own. Run with OBJC_PRINT_LOAD_METHODS=YES, "+[NSObject load]" appears once when libSystem calls _objc_init
// (libobjc's own image is then sent its init) and never without that call: this is what the call is for.
#include "libobjc_run.h"
#include <objc/NSObject.h>
int main(void)
{
	id o = [NSObject new];
	out("obj=%d\n", o != nil);
	[o release];
	return 0;
}
