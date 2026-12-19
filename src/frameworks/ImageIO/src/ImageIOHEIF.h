/* Copyright (C) 2026 Lubos Dolezel */
#import <Onyx2D/O2ImageSource.h>

@class O2DataProvider;

__attribute__((visibility("hidden"))) O2ImageSourceRef ImageIOHEIFSourceCreate(O2DataProvider *provider, CFDictionaryRef options);
__attribute__((visibility("hidden"))) size_t ImageIOHEIFPrimaryIndex(O2ImageSource *source);
__attribute__((visibility("hidden"))) bool ImageIOHEICAvailable(void);
__attribute__((visibility("hidden"))) bool ImageIOAVIFAvailable(void);
