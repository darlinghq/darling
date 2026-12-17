// Copyright (C) 2026 Lubos Dolezel

#ifndef DARLING_CACHEDELETE_H
#define DARLING_CACHEDELETE_H

#include <CoreFoundation/CFDictionary.h>

CF_EXTERN_C_BEGIN

// Requests cache reclamation from the cache-delete service. The async reply
// supplies the service's result, or a dictionary with CACHE_DELETE_ERROR when
// the volume is invalid or the connection fails.
CF_EXPORT void CacheDeletePurgeAsync(CFDictionaryRef options, void (^completion)(CFDictionaryRef result));

CF_EXTERN_C_END

#endif
