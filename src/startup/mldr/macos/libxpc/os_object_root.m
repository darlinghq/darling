// SPDX-License-Identifier: GPL-3.0-only
// The root class OS_object of the XPC objects. Darling's libdispatch for this build has no Objective-C (HAVE_OBJC=0), so the class is not
// there; the headers say it is a subclass of NSObject, and that is all it is here. Objects are made by _os_object_alloc_realized (calloc
// and the class pointer as isa), and their retain and release are the runtime's own. The only addition: the statically allocated objects
// (xpc_bool_true, xpc_bool_false, the error objects, xpc_null) carry the refcount INT_MAX and are never retained, released or freed.
#import <xpc/objects/base.h>
#include <limits.h>

__attribute__((visibility("default")))
@implementation OS_object

static inline BOOL is_global(id o) { return ((struct xpc_object_s*)o)->os_obj_ref_cnt == _OS_OBJECT_GLOBAL_REFCNT; }

- (id)retain { return is_global(self) ? self : [super retain]; }
- (oneway void)release { if (!is_global(self)) [super release]; }
- (id)autorelease { return is_global(self) ? self : [super autorelease]; }
- (NSUInteger)retainCount { return is_global(self) ? (NSUInteger)INT_MAX : [super retainCount]; }
- (BOOL)retainWeakReference { return is_global(self) ? YES : [super retainWeakReference]; }
- (BOOL)allowsWeakReference { return is_global(self) ? YES : [super allowsWeakReference]; }
- (void)dealloc { if (!is_global(self)) [super dealloc]; }
- (void)_xref_dispose { }

@end
