#import <ImageIO/CGImageDestination.h>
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

// Set on a destination (associated object) when an image could not be added; Finalize then fails.
static char ImageIOFailureKey;

const CFStringRef kCGImageDestinationLossyCompressionQuality=(CFStringRef)@"kCGImageDestinationLossyCompressionQuality";
const CFStringRef kCGImageDestinationBackgroundColor=(CFStringRef)@"kCGImageDestinationBackgroundColor";
const CFStringRef kCGImageDestinationDPI=(CFStringRef)@"kCGImageDestinationDPI";
const CFStringRef kCGImageDestinationEmbedThumbnail = CFSTR("kCGImageDestinationEmbedThumbnail");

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

void CGImageDestinationAddImageFromSource(CGImageDestinationRef self,CGImageSourceRef imageSource,size_t index,CFDictionaryRef properties) {
   if (maxPixelSizeLimit(properties)!=0) {
      O2ImageRef image=O2ImageSourceCreateImageAtIndex((O2ImageSourceRef)imageSource,index,NULL);
      CGImageDestinationAddImage(self,(CGImageRef)image,properties);
      O2ImageRelease(image);
      return;
   }
   O2ImageDestinationAddImageFromSource((O2ImageDestinationRef)self,(O2ImageSourceRef)imageSource,index,properties);
}


bool CGImageDestinationFinalize(CGImageDestinationRef self) {
   if (objc_getAssociatedObject((id)self,&ImageIOFailureKey)!=nil) {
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
