// Copyright (C) 2026 Lubos Dolezel

#ifndef DARLING_CACHEDELETE_H
#define DARLING_CACHEDELETE_H

#include <CoreFoundation/CFDictionary.h>
#include <CoreFoundation/CFString.h>

CF_EXTERN_C_BEGIN

// Requests cache reclamation from the cache-delete service. The async reply
// supplies the service's result, or a dictionary with CACHE_DELETE_ERROR when
// the volume is invalid or the connection fails.
CF_EXPORT void CacheDeletePurgeAsync(CFDictionaryRef options, void (^completion)(CFDictionaryRef result));

// Queries purgeable space for the volume in options synchronously. Returns a
// retained dictionary from the service, or one containing CACHE_DELETE_ERROR
// when the volume is invalid or the service cannot be reached.
CF_EXPORT CFDictionaryRef CacheDeleteCopyPurgeableSpaceWithInfo(CFDictionaryRef options);

// Requests cache reclamation asynchronously and returns a retained UUID token
// string identifying the request. When completion is non-NULL, invokes it with
// the service's reply dictionary or a dictionary containing CACHE_DELETE_ERROR.
CF_EXPORT CF_RETURNS_RETAINED CFStringRef CacheDeletePurgeSpaceWithInfo(CFDictionaryRef options, void (^completion)(CFDictionaryRef result));

CF_EXTERN_C_END

#endif
