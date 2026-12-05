#import <ImageIO/CGImageDestination.h>
#import <Onyx2D/O2ImageDestination.h>
#import <Onyx2D/O2ImageSource.h>
#import <Onyx2D/O2BitmapContext.h>
#import <Onyx2D/O2ColorSpace.h>
#import <Onyx2D/O2Context.h>
#import <Onyx2D/O2Image.h>

#include <CoreFoundation/CoreFoundation.h>
#include <limits.h>
#include <math.h>
#include <objc/runtime.h>
#include <stdint.h>

// Set on a destination (associated object) when an image could not be added; Finalize then fails.
static char ImageIOFailureKey;
static char ImageIODestinationPropertiesKey;
static char ImageIODestinationFinalizedKey;
// Bound temporary resize storage so a large requested raster fails cleanly.
static const size_t MaxResizedImageBytes=(size_t)512*1024*1024;

const CFStringRef kCGImageDestinationLossyCompressionQuality=(CFStringRef)@"kCGImageDestinationLossyCompressionQuality";
const CFStringRef kCGImageDestinationBackgroundColor=(CFStringRef)@"kCGImageDestinationBackgroundColor";
const CFStringRef kCGImageDestinationDPI=(CFStringRef)@"kCGImageDestinationDPI";
const CFStringRef kCGImageDestinationEmbedThumbnail = CFSTR("kCGImageDestinationEmbedThumbnail");
const CFStringRef kCGImageDestinationImageMaxPixelSize = CFSTR("kCGImageDestinationImageMaxPixelSize");
const CFStringRef kCGImageDestinationOptimizeColorForSharing = CFSTR("kCGImageDestinationOptimizeColorForSharing");
const CFStringRef kCGImageDestinationPreserveGainMap = CFSTR("kCGImageDestinationPreserveGainMap");

typedef enum {
   MaxPixelSizeAbsent,
   MaxPixelSizeValid,
} MaxPixelSizeStatus;

static void markDestinationFailed(CGImageDestinationRef destination) {
   if (destination != NULL) {
      objc_setAssociatedObject((id)destination,&ImageIOFailureKey,(id)kCFBooleanTrue,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
   }
}

static void mergeProperty(const void *key, const void *value, void *context) {
   CFDictionarySetValue((CFMutableDictionaryRef)context,key,value);
}

static CFDictionaryRef copyEffectiveProperties(CGImageDestinationRef destination,CFDictionaryRef properties) {
   CFDictionaryRef allProperties=(CFDictionaryRef)objc_getAssociatedObject((id)destination,&ImageIODestinationPropertiesKey);
   if (allProperties==NULL) {
      return properties==NULL ? NULL : (CFDictionaryRef)CFRetain(properties);
   }
   if (properties==NULL) {
      return (CFDictionaryRef)CFRetain(allProperties);
   }

   CFMutableDictionaryRef combined=CFDictionaryCreateMutable(kCFAllocatorDefault,0,&kCFTypeDictionaryKeyCallBacks,&kCFTypeDictionaryValueCallBacks);
   if (combined==NULL) {
      return NULL;
   }
   CFDictionaryApplyFunction(allProperties,mergeProperty,combined);
   CFDictionaryApplyFunction(properties,mergeProperty,combined);
   return combined;
}

static MaxPixelSizeStatus maxPixelSizeFromProperties(CFDictionaryRef properties,long double *limit) {
   const void *value=NULL;
   if (properties==NULL || !CFDictionaryGetValueIfPresent(properties,kCGImageDestinationImageMaxPixelSize,&value)) {
      return MaxPixelSizeAbsent;
   }
   if (value==NULL || CFGetTypeID(value)!=CFNumberGetTypeID()) {
      return MaxPixelSizeAbsent;
   }

   double number=0;
   if (!CFNumberGetValue((CFNumberRef)value,kCFNumberDoubleType,&number) || !isfinite(number) || number<1.0) {
      return MaxPixelSizeAbsent;
   }
   *limit=(long double)number;
   return MaxPixelSizeValid;
}

static bool dimensionsWithinLimit(O2ImageRef image,long double limit,size_t *width,size_t *height) {
   size_t sourceWidth=O2ImageGetWidth(image);
   size_t sourceHeight=O2ImageGetHeight(image);
   if (sourceWidth==0 || sourceHeight==0) {
      return false;
   }

   *width=sourceWidth;
   *height=sourceHeight;
   size_t longest=sourceWidth>sourceHeight ? sourceWidth : sourceHeight;
   if (limit>=(long double)longest) {
      return true;
   }

   size_t longSide=(size_t)floorl(limit);
   if (longSide==0) {
      return false;
   }
   if (sourceWidth>=sourceHeight) {
      *width=longSide;
      long double scaled=(long double)sourceHeight*(long double)longSide/(long double)sourceWidth;
      *height=(size_t)floorl(scaled);
   } else {
      *height=longSide;
      long double scaled=(long double)sourceWidth*(long double)longSide/(long double)sourceHeight;
      *width=(size_t)floorl(scaled);
   }
   if (*width==0) *width=1;
   if (*height==0) *height=1;
   return *width<=longSide && *height<=longSide;
}

// Resizing is currently supported for 8-bit RGB images represented with 24 or
// 32 bits per pixel. Other layouts fail closed instead of being silently
// converted to a lower-precision or different-color-space image.
static O2ImageRef createScaledImage(O2ImageRef image,size_t width,size_t height) {
   O2ColorSpaceRef colorSpace=O2ImageGetColorSpace(image);
   size_t sourceWidth=O2ImageGetWidth(image);
   size_t sourceHeight=O2ImageGetHeight(image);
   size_t bitsPerPixel=O2ImageGetBitsPerPixel(image);
   if (colorSpace==NULL || O2ColorSpaceGetModel(colorSpace)!=kO2ColorSpaceModelRGB ||
       O2ImageGetBitsPerComponent(image)!=8 ||
       (bitsPerPixel!=24 && bitsPerPixel!=32)) {
      return NULL;
   }
   if (sourceWidth>INT_MAX || sourceHeight>INT_MAX || width>INT_MAX || height>INT_MAX ||
       width>SIZE_MAX/32 || height>SIZE_MAX/(width*4) ||
       height>MaxResizedImageBytes/(width*4)) {
      return NULL;
   }

   O2ContextRef context=NULL;
   O2ImageRef scaled=NULL;
   @try {
      context=O2BitmapContextCreate(NULL,width,height,8,0,colorSpace,
                                    kO2ImageAlphaPremultipliedLast|kO2BitmapByteOrder32Little);
      if (context!=NULL) {
         O2ContextSetInterpolationQuality(context,kO2InterpolationHigh);
         O2ContextDrawImage(context,O2RectMake(0,0,width,height),image);
         O2ContextFlush(context);
         scaled=O2BitmapContextCreateImage(context);
      }
   } @catch (NSException *exception) {
      scaled=NULL;
   } @finally {
      if (context!=NULL) O2ContextRelease(context);
   }
   return scaled;
}

static void addImageWithProperties(CGImageDestinationRef destination,O2ImageRef image,CFDictionaryRef properties) {
   if (image==NULL) {
      markDestinationFailed(destination);
      return;
   }

   long double limit=0;
   MaxPixelSizeStatus status=maxPixelSizeFromProperties(properties,&limit);

   if (status==MaxPixelSizeValid) {
      size_t width=0,height=0;
      if (!dimensionsWithinLimit(image,limit,&width,&height)) {
         markDestinationFailed(destination);
         return;
      }
      if (width!=O2ImageGetWidth(image) || height!=O2ImageGetHeight(image)) {
         O2ImageRef scaled=createScaledImage(image,width,height);
         if (scaled==NULL) {
            markDestinationFailed(destination);
            return;
         }
         O2ImageDestinationAddImage((O2ImageDestinationRef)destination,scaled,properties);
         O2ImageRelease(scaled);
         return;
      }
   }
   O2ImageDestinationAddImage((O2ImageDestinationRef)destination,image,properties);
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
   if (self==NULL) return;
   CFDictionaryRef copy=properties==NULL ? NULL : CFDictionaryCreateCopy(kCFAllocatorDefault,properties);
   if (properties!=NULL && copy==NULL) {
      markDestinationFailed(self);
      return;
   }
   objc_setAssociatedObject((id)self,&ImageIODestinationPropertiesKey,(id)copy,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
   if (copy!=NULL) CFRelease(copy);
   O2ImageDestinationSetProperties((O2ImageDestinationRef)self,properties);
}

void CGImageDestinationAddImage(CGImageDestinationRef self,CGImageRef image,CFDictionaryRef properties) {
   if (self==NULL || objc_getAssociatedObject((id)self,&ImageIODestinationFinalizedKey)!=nil) return;
   CFDictionaryRef effective=copyEffectiveProperties(self,properties);
   if ((properties!=NULL || objc_getAssociatedObject((id)self,&ImageIODestinationPropertiesKey)!=NULL) && effective==NULL) {
      markDestinationFailed(self);
      return;
   }
   addImageWithProperties(self,(O2ImageRef)image,effective);
   if (effective!=NULL) CFRelease(effective);
}

void CGImageDestinationAddImageFromSource(CGImageDestinationRef self,CGImageSourceRef imageSource,size_t index,CFDictionaryRef properties) {
   if (self==NULL || objc_getAssociatedObject((id)self,&ImageIODestinationFinalizedKey)!=nil) return;
   if (imageSource==NULL) {
      markDestinationFailed(self);
      return;
   }
   CFDictionaryRef effective=copyEffectiveProperties(self,properties);
   if ((properties!=NULL || objc_getAssociatedObject((id)self,&ImageIODestinationPropertiesKey)!=NULL) && effective==NULL) {
      markDestinationFailed(self);
      return;
   }
   long double limit=0;
   MaxPixelSizeStatus status=maxPixelSizeFromProperties(effective,&limit);
   if (status==MaxPixelSizeValid) {
      O2ImageRef image=O2ImageSourceCreateImageAtIndex((O2ImageSourceRef)imageSource,index,NULL);
      if (image==NULL) {
         markDestinationFailed(self);
      } else {
         addImageWithProperties(self,image,effective);
         O2ImageRelease(image);
      }
   } else {
      O2ImageDestinationAddImageFromSource((O2ImageDestinationRef)self,(O2ImageSourceRef)imageSource,index,effective);
   }
   if (effective!=NULL) CFRelease(effective);
}


bool CGImageDestinationFinalize(CGImageDestinationRef self) {
   if (self==NULL || objc_getAssociatedObject((id)self,&ImageIODestinationFinalizedKey)!=nil) {
      return false;
   }
   objc_setAssociatedObject((id)self,&ImageIODestinationFinalizedKey,(id)kCFBooleanTrue,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
   if (objc_getAssociatedObject((id)self,&ImageIOFailureKey)!=nil) {
      O2ImageDestinationFinalize((O2ImageDestinationRef)self);
      return false;
   }
   return O2ImageDestinationFinalize((O2ImageDestinationRef)self);
}

// The CGImageMetadata functions below are limited: tags are kept in a plain
// dictionary keyed by path and are not written into the encoded image, so
// AddImageAndMetadata adds the image and drops the metadata.
void CGImageDestinationAddImageAndMetadata(CGImageDestinationRef self, CGImageRef image, CGImageMetadataRef metadata, CFDictionaryRef properties) {
   CGImageDestinationAddImage(self, image, properties);
}

CGMutableImageMetadataRef CGImageMetadataCreateMutable(void) {
   return (CGMutableImageMetadataRef)CFDictionaryCreateMutable(kCFAllocatorDefault, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
}

CGImageMetadataTagRef CGImageMetadataTagCreate(CFStringRef xmlns, CFStringRef prefix, CFStringRef name, int type, CFTypeRef value) {
   return (CGImageMetadataTagRef)CFRetain(value ? value : (CFTypeRef)kCFNull);
}

bool CGImageMetadataSetTagWithPath(CGMutableImageMetadataRef metadata, CGImageMetadataTagRef parent, CFStringRef path, CGImageMetadataTagRef tag) {
   if (metadata && path && tag) {
      CFDictionarySetValue((CFMutableDictionaryRef)metadata, path, (const void*)tag);
      return true;
   }
   return false;
}
