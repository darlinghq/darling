// CFLAGS: -framework Foundation -framework ImageIO
// Copyright (C) 2026 Lubos Dolezel
//
// Image metadata and XMP: image properties set as XMP properties (the property names macOS 26.7.3 uses, black-box
// observation), the XMP packet of a metadata object read back, the mutable copy, and data that is not XMP. Prints OK,
// or the failures with a non-zero status.
#import <Foundation/Foundation.h>
#import <ImageIO/ImageIO.h>
#include <stdio.h>

static int failures;

static void expect(BOOL ok, const char *what)
{
	if (!ok)
	{
		printf("FAIL: %s\n", what);
		failures++;
	}
}

static BOOL valueIs(CGImageMetadataRef metadata, CFStringRef path, NSString *wanted)
{
	NSString *value = (NSString *) CGImageMetadataCopyStringValueWithPath(metadata, NULL, path);
	BOOL same = wanted ? [value isEqualToString:wanted] : value == nil;
	[value release];
	return same;
}

int main(void)
{
	NSAutoreleasePool *pool = [NSAutoreleasePool new];
	CGMutableImageMetadataRef metadata = CGImageMetadataCreateMutable();

	expect(CGImageMetadataSetValueMatchingImageProperty(metadata, kCGImagePropertyExifDictionary,
		kCGImagePropertyExifUserComment, CFSTR("a <&> b")), "Exif user comment");
	expect(CGImageMetadataSetValueMatchingImageProperty(metadata, kCGImagePropertyTIFFDictionary,
		kCGImagePropertyTIFFMake, CFSTR("maker")), "TIFF make");
	expect(CGImageMetadataSetValueMatchingImageProperty(metadata, kCGImagePropertyTIFFDictionary,
		kCGImagePropertyTIFFOrientation, (CFTypeRef) [NSNumber numberWithInt:3]), "TIFF orientation");
	expect(CGImageMetadataSetValueMatchingImageProperty(metadata, kCGImagePropertyGPSDictionary,
		kCGImagePropertyGPSLatitude, (CFTypeRef) [NSNumber numberWithDouble:12.5]), "GPS latitude");
	expect(CGImageMetadataSetValueMatchingImageProperty(metadata, kCGImagePropertyIPTCDictionary,
		kCGImagePropertyIPTCKeywords, (CFTypeRef) [NSArray arrayWithObjects:@"one", @"two", nil]), "IPTC keywords");
	expect(!CGImageMetadataSetValueMatchingImageProperty(metadata, kCGImagePropertyExifDictionary, CFSTR("Nonsense"),
		CFSTR("x")), "unknown property");
	expect(!CGImageMetadataSetValueMatchingImageProperty(metadata, CFSTR("{Nope}"), kCGImagePropertyTIFFMake,
		CFSTR("x")), "unknown dictionary");

	CFDataRef data = CGImageMetadataCreateXMPData(metadata, NULL);
	expect(data != NULL, "XMP data");
	CGImageMetadataRef read = data ? CGImageMetadataCreateFromXMPData(data) : NULL;
	expect(read != NULL, "read it back");
	if (read)
	{
		expect(valueIs(read, CFSTR("exif:UserComment"), @"a <&> b"), "user comment read");
		expect(valueIs(read, CFSTR("tiff:Make"), @"maker"), "make read");
		expect(valueIs(read, CFSTR("tiff:Orientation"), @"3"), "orientation read");
		expect(valueIs(read, CFSTR("exif:GPSLatitude"), @"12.500000"), "latitude read");
		expect(valueIs(read, CFSTR("dc:subject"), @"one"), "first keyword");
		expect(valueIs(read, CFSTR("dc:subject[1]"), @"two"), "second keyword");
		expect(valueIs(read, CFSTR("dc:subject[2]"), nil), "no third keyword");
		CFRelease(read);
	}
	if (data)
		CFRelease(data);

	// the attribute form of a property, under a prefix of the document's own
	const char *packet = "<x:xmpmeta xmlns:x=\"adobe:ns:meta/\">"
		"<r:RDF xmlns:r=\"http://www.w3.org/1999/02/22-rdf-syntax-ns#\">"
		"<r:Description r:about=\"\" xmlns:t=\"http://ns.adobe.com/tiff/1.0/\" t:Model=\"m1\"/>"
		"</r:RDF></x:xmpmeta>";
	read = CGImageMetadataCreateFromXMPData((CFDataRef) [NSData dataWithBytes:packet length:strlen(packet)]);
	expect(read != NULL && valueIs(read, CFSTR("tiff:Model"), @"m1"), "attribute form");
	if (read)
		CFRelease(read);

	const char *notXMP[] = { "junk", "<a/>", "<x:xmpmeta xmlns:x=\"adobe:ns:meta/\"/>" };
	for (int i = 0; i < 3; i++)
	{
		read = CGImageMetadataCreateFromXMPData((CFDataRef) [NSData dataWithBytes:notXMP[i] length:strlen(notXMP[i])]);
		expect(read == NULL, "not XMP");
	}

	CGMutableImageMetadataRef copy = CGImageMetadataCreateMutableCopy(metadata);
	expect(copy != NULL, "mutable copy");
	if (copy)
	{
		expect(CGImageMetadataSetValueWithPath(copy, NULL, CFSTR("tiff:Make"), CFSTR("other")), "change the copy");
		expect(valueIs(copy, CFSTR("tiff:Make"), @"other"), "the copy changed");
		expect(valueIs(metadata, CFSTR("tiff:Make"), @"maker"), "the original did not");
		CFRelease(copy);
	}
	CFRelease(metadata);
	[pool drain];
	printf(failures ? "FAILED\n" : "OK\n");
	return failures != 0;
}
