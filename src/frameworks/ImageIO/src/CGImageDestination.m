#import <ImageIO/CGImageDestination.h>
#import <ImageIO/CGImageProperties.h>
#import <ImageIO/CGImageSource.h>
#import <Onyx2D/O2ImageDestination.h>
#import <Onyx2D/O2ImageSource.h>
#import <Onyx2D/O2BitmapContext.h>
#import <Onyx2D/O2ColorSpace.h>
#import <Onyx2D/O2Context.h>
#import <Onyx2D/O2Image.h>

#include <CoreFoundation/CoreFoundation.h>
#include <math.h>
#include <objc/runtime.h>
#include <stdint.h>

// The strings are the ones Apple's library holds, read with dlsym.
// Test: tests/src/imageio_format_constants.m
const CFStringRef kCGImageDestinationDateTime = CFSTR("kCGImageDestinationDateTime");
const CFStringRef kCGImageDestinationEncodeBaseIsSDR = CFSTR("kCGImageDestinationEncodeBaseIsSDR");
const CFStringRef kCGImageDestinationEncodeToISOHDR = CFSTR("kCGImageDestinationEncodeToISOHDR");
const CFStringRef kCGImageDestinationEncodeToSDR = CFSTR("kCGImageDestinationEncodeToSDR");
const CFStringRef kCGImageDestinationEncodeTonemapMode = CFSTR("kCGImageDestinationEncodeTonemapMode");
const CFStringRef kCGImageDestinationOrientation = CFSTR("kCGImageDestinationOrientation");

// Set on a destination (associated object) when an image could not be added; Finalize then fails.
static char ImageIOFailureKey;
static char ImageIOMetadataMutableKey;

const CFStringRef kCGImageDestinationLossyCompressionQuality=(CFStringRef)@"kCGImageDestinationLossyCompressionQuality";
const CFStringRef kCGImageDestinationBackgroundColor=(CFStringRef)@"kCGImageDestinationBackgroundColor";

// Each value is the constant's own name (read on macOS 26.7.3).
// Test: tests/src/imageio_property_names.c
//
// kCGImageDestinationImageMaxPixelSize is a CFNumber that Apple documents (ImageIO, kCGImageDestinationImageMaxPixelSize)
// as: if present, the destination rescales the image to fit within the maximum width and height; if absent, the native size
// is kept. Observed on macOS 26.7.3 and 10.14.4 (x86_64 and i386), where the documentation is silent, and followed here:
//  - the image is scaled so that its longer side is exactly the limit, so a limit above the image's size enlarges it (a 40x20
//    image at 100 is written as 100x50), and an image whose longer side is the limit is added unchanged;
//  - the other side is the exact proportion truncated, with a minimum of one pixel (40x20 at 7 is 7x3, 40x1 at 10 is 10x1);
//  - CGImageDestinationAddImageFromSource does the same as AddImage (10.14.4; 26.7.3 only reduces there and rounds the
//    other side to nearest, which is not followed);
//  - the key is read from the per-image properties of those two calls, not from the options of CGImageDestinationCreate...
//    and not from CGImageDestinationSetProperties; every format of the destination honours it;
//  - the value is a number: a double is truncated to an integer (10.5 is 10), and a number below 1, a NaN, and a number from
//    about 1e10 up (the cutoff is not known; 2^31 is used here) leave the image alone; a string and a boolean are ignored
//    (26.7.3 reads a numeric string and a boolean as numbers, which is not followed because 10.14.4 ignores them).
// Chosen where macOS gives no answer: the scaled copy is a device RGB bitmap, and an image that cannot be scaled (the bitmap
// cannot be allocated) is not added at full size and Finalize returns false.
// Test: tests/imageio-destination-max-pixel-size.c
// OptimizeColorForSharing, PreserveGainMap and EmbedThumbnail are accepted and have no effect yet.
const CFStringRef kCGImageDestinationImageMaxPixelSize = CFSTR("kCGImageDestinationImageMaxPixelSize");
const CFStringRef kCGImageDestinationOptimizeColorForSharing = CFSTR("kCGImageDestinationOptimizeColorForSharing");
const CFStringRef kCGImageDestinationPreserveGainMap = CFSTR("kCGImageDestinationPreserveGainMap");
// Like the options above, the value is the constant's own name (inferred, not observed on macOS).
// Test: tests/src/imageio_tga_tiff_keys.c
const CFStringRef kCGImageDestinationEmbedThumbnail = CFSTR("kCGImageDestinationEmbedThumbnail");

// Exported by macOS and imported by Mac apps. The values were read by calling
// dlsym on each constant; nothing here acts on these keys yet.
// Test: tests/src/imageio_property_names.c
const CFStringRef kCGImageDestinationEncodeAlternateColorSpace = CFSTR("kCGImageDestinationEncodeAlternateColorSpace");
const CFStringRef kCGImageDestinationEncodeBaseColorSpace = CFSTR("kCGImageDestinationEncodeBaseColorSpace");
const CFStringRef kCGImageDestinationEncodeBasePixelFormatRequest = CFSTR("kCGImageDestinationEncodeBasePixelFormatRequest");
const CFStringRef kCGImageDestinationEncodeGainMapPixelFormatRequest = CFSTR("kCGImageDestinationEncodeGainMapPixelFormatRequest");
const CFStringRef kCGImageDestinationEncodeGainMapSubsampleFactor = CFSTR("kCGImageDestinationEncodeGainMapSubsampleFactor");
const CFStringRef kCGImageDestinationEncodeGenerateGainMapWithBaseImage = CFSTR("kCGImageDestinationEncodeGenerateGainMapWithBaseImage");
const CFStringRef kCGImageDestinationEncodeIsBaseImage = CFSTR("kCGImageDestinationEncodeIsBaseImage");
const CFStringRef kCGImageDestinationEncodeRequest = CFSTR("kCGImageDestinationEncodeRequest");
const CFStringRef kCGImageDestinationEncodeRequestOptions = CFSTR("kCGImageDestinationEncodeRequestOptions");
const CFStringRef kCGImageDestinationEncodeToISOGainmap = CFSTR("kCGImageDestinationEncodeToISOGainmap");
const CFStringRef kCGImageDestinationMergeMetadata = CFSTR("kCGImageDestinationMergeMetadata");
const CFStringRef kCGImageDestinationMetadata = CFSTR("kCGImageDestinationMetadata");
const CFStringRef kCGImageMetadataShouldExcludeGPS = CFSTR("kCGImageMetadataShouldExcludeGPS");

// Imported by Preview; read on macOS 26 the same way, and not acted on either.
// Test: tests/src/imageio_property_names.c
const CFStringRef kCGImageCopyFileSetOrientation = CFSTR("kCGImageCopyFileSetOrientation");
const CFStringRef kCGImageDestinationICCProfile = CFSTR("kCGImageDestinationICCProfile");

// The limit the properties hold under kCGImageDestinationImageMaxPixelSize: a number of at least 1 (truncated) and below
// 2^31, else 0 (no limit).
static size_t maxPixelSizeLimit(CFDictionaryRef properties) {
   CFTypeRef value=properties!=NULL?CFDictionaryGetValue(properties,kCGImageDestinationImageMaxPixelSize):NULL;
   double requested=0;
   if (value==NULL || CFGetTypeID(value)!=CFNumberGetTypeID() || !CFNumberGetValue((CFNumberRef)value,kCFNumberDoubleType,&requested) || !(requested>=1) || !(requested<2147483648.0)) {
      return 0;
   }
   return (size_t)requested;
}

static size_t longerSide(O2ImageRef image) {
   const size_t width=O2ImageGetWidth(image),height=O2ImageGetHeight(image);
   return width>height?width:height;
}

// A new RGBA copy of `image` whose longer side is `limit` pixels, aspect ratio kept, the other side truncated to at least one
// pixel. The caller has checked that the longer side is not `limit` already. NULL when the bitmap cannot be made (the bitmap
// allocation can also raise).
static O2ImageRef createImageWithin(O2ImageRef image,size_t limit) {
   size_t width=O2ImageGetWidth(image),height=O2ImageGetHeight(image);
   const size_t longer=longerSide(image);
   // One division of an exact product, so a proportion that is a whole number comes out whole.
   width=width==longer?limit:(size_t)fmax(1,floor((double)width*(double)limit/(double)longer));
   height=height==longer?limit:(size_t)fmax(1,floor((double)height*(double)limit/(double)longer));
   O2ColorSpaceRef colorSpace=O2ColorSpaceCreateDeviceRGB();
   O2ContextRef context=O2BitmapContextCreate(NULL,width,height,8,width*4,colorSpace,kO2ImageAlphaPremultipliedLast|kO2BitmapByteOrder32Big);
   O2ColorSpaceRelease(colorSpace);
   O2ImageRef result=NULL;
   if (context!=NULL) {
      O2ContextSetInterpolationQuality(context,kO2InterpolationHigh);
      O2ContextDrawImage(context,O2RectMake(0,0,width,height),image);
      result=O2BitmapContextCreateImage(context);
      O2ContextRelease(context);
   }
   return result;
}

CFTypeID CGImageDestinationGetTypeID(void) {
   return O2ImageDestinationGetTypeID();
}

CFArrayRef CGImageDestinationCopyTypeIdentifiers(void) {
   return O2ImageDestinationCopyTypeIdentifiers();
}

CGImageDestinationRef CGImageDestinationCreateWithData(CFMutableDataRef data,CFStringRef type,size_t imageCount,CFDictionaryRef options) {
   return (CGImageDestinationRef)O2ImageDestinationCreateWithData(data,type,imageCount,options);
}

CGImageDestinationRef CGImageDestinationCreateWithDataConsumer(CGDataConsumerRef dataConsumer,CFStringRef type,size_t imageCount,CFDictionaryRef options) {
   return (CGImageDestinationRef)O2ImageDestinationCreateWithDataConsumer((O2DataConsumerRef)dataConsumer,type,imageCount,options);
}

CGImageDestinationRef CGImageDestinationCreateWithURL(CFURLRef url,CFStringRef type,size_t imageCount,CFDictionaryRef options) {
   return (CGImageDestinationRef)O2ImageDestinationCreateWithURL(url,type,imageCount,options);
}

void CGImageDestinationSetProperties(CGImageDestinationRef self,CFDictionaryRef properties) {
   O2ImageDestinationSetProperties((O2ImageDestinationRef)self,properties);
}

void CGImageDestinationAddImage(CGImageDestinationRef self,CGImageRef image,CFDictionaryRef properties) {
   size_t limit=maxPixelSizeLimit(properties);
   if (limit!=0 && image!=NULL && longerSide((O2ImageRef)image)!=limit) {
      O2ImageRef scaled=NULL;
      @try {
         scaled=createImageWithin((O2ImageRef)image,limit);
      } @catch (NSException *exception) {
         scaled=NULL;
      }
      if (scaled==NULL) {
         // Never fall back to the full-size image: the caller asked for a bounded one.
         objc_setAssociatedObject((id)self,&ImageIOFailureKey,(id)kCFBooleanTrue,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
         return;
      }
      O2ImageDestinationAddImage((O2ImageDestinationRef)self,scaled,properties);
      O2ImageRelease(scaled);
      return;
   }
   O2ImageDestinationAddImage((O2ImageDestinationRef)self,(O2ImageRef)image,properties);
}

// One key of the given properties over those of the source: kCFNull removes it (the documentation of
// CGImageDestinationAddImageFromSource), a dictionary over a dictionary is merged the same way, anything else replaces.
static void mergeProperty(const void *key, const void *value, void *context) {
   CFMutableDictionaryRef result=(CFMutableDictionaryRef)context;
   CFTypeRef old=CFDictionaryGetValue(result,key);
   if (value==kCFNull) {
      CFDictionaryRemoveValue(result,key);
   } else if (old!=NULL && CFGetTypeID(old)==CFDictionaryGetTypeID() && CFGetTypeID(value)==CFDictionaryGetTypeID()) {
      CFMutableDictionaryRef merged=CFDictionaryCreateMutableCopy(NULL,0,(CFDictionaryRef)old);
      CFDictionaryApplyFunction((CFDictionaryRef)value,mergeProperty,merged);
      CFDictionarySetValue(result,key,merged);
      CFRelease(merged);
   } else {
      CFDictionarySetValue(result,key,value);
   }
}

// The image keeps the properties it has in its source, changed by those given.
void CGImageDestinationAddImageFromSource(CGImageDestinationRef self,CGImageSourceRef imageSource,size_t index,CFDictionaryRef properties) {
   CFDictionaryRef original=imageSource!=NULL?CGImageSourceCopyPropertiesAtIndex(imageSource,index,NULL):NULL;
   CFMutableDictionaryRef merged=original!=NULL?CFDictionaryCreateMutableCopy(NULL,0,original):
      CFDictionaryCreateMutable(NULL,0,&kCFTypeDictionaryKeyCallBacks,&kCFTypeDictionaryValueCallBacks);
   if (original!=NULL) {
      CFRelease(original);
   }
   if (properties!=NULL) {
      CFDictionaryApplyFunction(properties,mergeProperty,merged);
   }
   if (maxPixelSizeLimit(properties)!=0) {
      O2ImageRef image=O2ImageSourceCreateImageAtIndex((O2ImageSourceRef)imageSource,index,NULL);
      CGImageDestinationAddImage(self,(CGImageRef)image,merged);
      O2ImageRelease(image);
   } else {
      O2ImageDestinationAddImageFromSource((O2ImageDestinationRef)self,(O2ImageSourceRef)imageSource,index,merged);
   }
   CFRelease(merged);
}


bool CGImageDestinationFinalize(CGImageDestinationRef self) {
   if (objc_getAssociatedObject((id)self,&ImageIOFailureKey)!=nil) {
      return false;
   }
   return O2ImageDestinationFinalize((O2ImageDestinationRef)self);
}

static void setError(CFErrorRef *error, CFStringRef domain, CFIndex code, CFStringRef description) {
   if (error != NULL) {
      const void *key = kCFErrorDescriptionKey, *value = description;
      *error = CFErrorCreateWithUserInfoKeysAndValues(NULL, domain, code, &key, &value, 1);
   }
}

// Copies the file as it is. The options can change its metadata, which nothing here can write, so a call with one of them
// fails instead of, say, leaving the GPS position in. As on macOS 26 options without any of them are a bad argument, and
// after a copy Finalize returns false. Not as there: a copy after an image was added, or a second copy, fails, and a bad
// value of a known key (orientation 9) is an unsupported format like a good one.
// Test: tests/src/imageio_copy_image_source.c
bool CGImageDestinationCopyImageSource(CGImageDestinationRef self, CGImageSourceRef source, CFDictionaryRef options, CFErrorRef *error) {
   if (options != NULL) {
      const CFStringRef keys[] = { kCGImageDestinationMetadata, kCGImageDestinationMergeMetadata, kCGImageMetadataShouldExcludeXMP,
                                   kCGImageMetadataShouldExcludeGPS, kCGImageDestinationDateTime, kCGImageDestinationOrientation };
      bool known = false;
      for (size_t i = 0; i < sizeof(keys) / sizeof(keys[0]); i++) {
         known = known || CFDictionaryContainsKey(options, keys[i]);
      }
      setError(error, kCFErrorDomainCGImageMetadata, known ? kCGImageMetadataErrorUnsupportedFormat : kCGImageMetadataErrorBadArgument,
               known ? CFSTR("Changing the metadata of an image file is not supported.") : CFSTR("The options hold no key this function knows."));
      return false;
   }
   if (!O2ImageDestinationCopyImageSource((O2ImageDestinationRef)self, (O2ImageSourceRef)source)) {
      setError(error, kCFErrorDomainOSStatus, -50 /* paramErr */, CFSTR("The image file could not be copied to this destination."));
      return false;
   }
   return true;
}

// The CGImageMetadata functions below are limited: tags are kept in a plain
// dictionary keyed by path and are not written into the encoded image, so
// AddImageAndMetadata adds the image and drops the metadata.
void CGImageDestinationAddImageAndMetadata(CGImageDestinationRef self, CGImageRef image, CGImageMetadataRef metadata, CFDictionaryRef properties) {
   CGImageDestinationAddImage(self, image, properties);
}

// No encoder here can write depth, mattes or gain maps (that takes HEIC auxiliary images or JPEG MPF), so the data is
// dropped and the image added before it is written without it. The function has no result to report that with.
// Test: tests/src/imageio_auxiliary_data.c
void CGImageDestinationAddAuxiliaryDataInfo(CGImageDestinationRef self, CFStringRef auxiliaryImageDataType, CFDictionaryRef auxiliaryDataInfoDictionary) {
   // not dispatch_once: the ppc slice is built without Blocks and libdispatch
   static int logged;
   if (!__sync_lock_test_and_set(&logged, 1)) {
      // %@ prints a NULL type as (null)
      NSLog(@"ImageIO: auxiliary data (depth, mattes, gain maps) is not written; first type: %@", auxiliaryImageDataType);
   }
}

__attribute__((visibility("hidden"))) bool _CGImageMetadataIsOwnedDict(CFTypeRef obj);
__attribute__((visibility("hidden")))
bool _CGImageMetadataIsOwnedDict(CFTypeRef obj) {
   return obj != NULL &&
          CFGetTypeID(obj) == CFDictionaryGetTypeID() &&
          objc_getAssociatedObject((id)obj, &ImageIOMetadataMutableKey) != nil;
}

static bool _CGImageMetadataSetEntry(CGMutableImageMetadataRef metadata, CGImageMetadataTagRef parent, CFStringRef path, CFTypeRef value) {
   if (!_CGImageMetadataIsOwnedDict(metadata) || !path || CFGetTypeID(path) != CFStringGetTypeID() || !value || parent != NULL) {
      return false;
   }
   if (CFGetTypeID(value) == CFStringGetTypeID()) {
      CFStringRef copy = CFStringCreateCopy(kCFAllocatorDefault, (CFStringRef)value);
      if (!copy) {
         return false;
      }
      CFDictionarySetValue((CFMutableDictionaryRef)metadata, path, copy);
      CFRelease(copy);
      return true;
   }
   CFDictionarySetValue((CFMutableDictionaryRef)metadata, path, value);
   return true;
}

// The index of "[n]" where n is a number, at "open" in the path; NSNotFound otherwise.
// *end is set to the position after the "]".
static NSUInteger _CGImageMetadataIndexAt(NSString *path, NSUInteger open, NSUInteger *end) {
   NSUInteger position = open + 1, index = 0;
   if (open >= [path length] || [path characterAtIndex:open] != '[') {
      return NSNotFound;
   }
   while (position < [path length]) {
      unichar digit = [path characterAtIndex:position++];
      if (digit == ']' && position > open + 2) {
         *end = position;
         return index;
      }
      if (digit < '0' || digit > '9' || index > 100000000) {
         break;
      }
      // "[01]" is no index: it would collide with "[1]"
      if (index == 0 && position > open + 2) {
         break;
      }
      index = index * 10 + (digit - '0');
   }
   return NSNotFound;
}

// "name[n]" is the element n (0-based) of the array stored at "name"
static bool _CGImageMetadataRemoveElement(NSMutableDictionary *values, NSString *name, NSUInteger element) {
   NSArray *array = [values objectForKey:name];
   if (![array isKindOfClass:[NSArray class]] || element >= [array count]) {
      return false;
   }
   NSMutableArray *rest = [NSMutableArray arrayWithArray:array];
   [rest removeObjectAtIndex:element];
   [values setObject:rest forKey:name];
   return true;
}

// Elements that are keys of their own move down over a removed one, as in an
// array, with whatever follows their "[n]". GUESS: macOS renumbers them so.
static void _CGImageMetadataRenumber(NSMutableDictionary *values, NSString *name, NSUInteger removedIndex) {
   NSString *prefix = [name stringByAppendingString:@"["];
   NSMutableArray *keys = [NSMutableArray array];
   NSMutableArray *moved = [NSMutableArray array];
   NSMutableArray *kept = [NSMutableArray array];
   NSUInteger end = 0;
   // No for...in, literals or Blocks: the ppc slice is built without them
   NSArray *all = [values allKeys];
   for (NSUInteger i = 0; i < [all count]; i++) {
      NSString *key = [all objectAtIndex:i];
      if (![key hasPrefix:prefix]) {
         continue;
      }
      NSUInteger index = _CGImageMetadataIndexAt(key, [name length], &end);
      if (index != NSNotFound && index > removedIndex) {
         [keys addObject:key];
         [moved addObject:[NSString stringWithFormat:@"%@[%lu]%@", name, (unsigned long)(index - 1),
                                                     [key substringFromIndex:end]]];
         [kept addObject:[values objectForKey:key]];
      }
   }
   // All out before any goes back in, so that no key is overwritten
   [values removeObjectsForKeys:keys];
   for (NSUInteger i = 0; i < [moved count]; i++) {
      [values setObject:[kept objectAtIndex:i] forKey:[moved objectAtIndex:i]];
   }
}

// The setter keeps a whole path as one key, so the fields ("."), elements ("[")
// and qualifiers ("?") of a tag are the keys that extend its path. GUESS: they go
// with the tag, and a path that only has such extensions counts as present. GUESS:
// an array whose last element is removed stays, empty. A parent tag is rejected,
// as in the setters.
// Test: tests/src/imageio_metadata.c
bool CGImageMetadataRemoveTagWithPath(CGMutableImageMetadataRef metadata, CGImageMetadataTagRef parent, CFStringRef path) {
   if (!_CGImageMetadataIsOwnedDict(metadata) || !path || CFGetTypeID(path) != CFStringGetTypeID() || parent != NULL) {
      return false;
   }
   NSMutableDictionary *values = (NSMutableDictionary *)metadata;
   NSString *target = (NSString *)path;
   bool removed = false;
   NSArray *keys = [values allKeys];
   for (NSUInteger i = 0; i < [keys count]; i++) {
      NSString *key = [keys objectAtIndex:i];
      if (![key hasPrefix:target]) {
         continue;
      }
      if ([key length] != [target length]) {
         unichar next = [key characterAtIndex:[target length]];
         if (next != '.' && next != '[' && next != '?') {
            continue;
         }
      }
      [values removeObjectForKey:key];
      removed = true;
   }
   NSRange open = [target rangeOfString:@"[" options:NSBackwardsSearch];
   NSUInteger end = 0;
   NSUInteger index = open.location == NSNotFound ? NSNotFound : _CGImageMetadataIndexAt(target, open.location, &end);
   if (index == NSNotFound || end != [target length]) {
      return removed;
   }
   NSString *name = [target substringToIndex:open.location];
   // Not a short circuit: "name[n]" may be both a key of its own and an element
   bool element = _CGImageMetadataRemoveElement(values, name, index);
   if (!removed && !element) {
      return false;
   }
   _CGImageMetadataRenumber(values, name, index);
   return true;
}

CGMutableImageMetadataRef CGImageMetadataCreateMutable(void) {
   CFMutableDictionaryRef dict = CFDictionaryCreateMutable(
      kCFAllocatorDefault, 0, &kCFCopyStringDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
   if (dict != NULL) {
      objc_setAssociatedObject((id)dict, &ImageIOMetadataMutableKey, (id)kCFBooleanTrue, OBJC_ASSOCIATION_ASSIGN);
   }
   return (CGMutableImageMetadataRef)dict;
}

CGImageMetadataTagRef CGImageMetadataTagCreate(CFStringRef xmlns, CFStringRef prefix, CFStringRef name, int type, CFTypeRef value) {
   if (!value) {
      return (CGImageMetadataTagRef)CFRetain(kCFNull);
   }
   if (CFGetTypeID(value) == CFStringGetTypeID()) {
      return (CGImageMetadataTagRef)CFStringCreateCopy(kCFAllocatorDefault, (CFStringRef)value);
   }
   return (CGImageMetadataTagRef)CFRetain(value);
}

bool CGImageMetadataSetTagWithPath(CGMutableImageMetadataRef metadata, CGImageMetadataTagRef parent, CFStringRef path, CGImageMetadataTagRef tag) {
   return _CGImageMetadataSetEntry(metadata, parent, path, (CFTypeRef)tag);
}

bool CGImageMetadataSetValueWithPath(CGMutableImageMetadataRef metadata, CGImageMetadataTagRef parent, CFStringRef path, CFTypeRef value) {
   if (value == (CFTypeRef)kCFNull) {
      return false;
   }
   return _CGImageMetadataSetEntry(metadata, parent, path, value);
}
