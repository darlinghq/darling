/* Copyright (c) 2008 Christopher J. W. Lloyd

Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the "Software"), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE. */

#include <CoreFoundation/CoreFoundation.h>
#include <ImageIO/CGImageProperties.h>

const CFStringRef kCGImagePropertyPixelHeight=(CFStringRef)@"PixelHeight";
const CFStringRef kCGImagePropertyOrientation=(CFStringRef)@"Orientation";

const CFStringRef kCGImagePropertyTIFFDictionary=(CFStringRef)@"{TIFF}";
const CFStringRef kCGImagePropertyExifDictionary=(CFStringRef)@"{Exif}";

const CFStringRef kCGImagePropertyTIFFXResolution=(CFStringRef)@"XResolution";
const CFStringRef kCGImagePropertyTIFFYResolution=(CFStringRef)@"YResolution";
const CFStringRef kCGImagePropertyTIFFOrientation=(CFStringRef)@"Orientation";

const CFStringRef kCGImagePropertyDPIHeight = CFSTR("DPIHeight");
const CFStringRef kCGImagePropertyDPIWidth = CFSTR("DPIWidth");
const CFStringRef kCGImagePropertyPixelWidth = CFSTR("PixelWidth");
const CFStringRef kCGImagePropertyPNGDictionary = CFSTR("{PNG}");
const CFStringRef kCGImagePropertyPNGGamma = CFSTR("Gamma");
const CFStringRef kCGImagePropertyGIFDelayTime = CFSTR("DelayTime");
const CFStringRef kCGImagePropertyGIFDictionary = CFSTR("{GIF}");
const CFStringRef kCGImagePropertyGIFLoopCount = CFSTR("LoopCount");
const CFStringRef kCGImagePropertyGIFUnclampedDelayTime = CFSTR("UnclampedDelayTime");
const CFStringRef kCGImagePropertyGIFHasGlobalColorMap = CFSTR("HasGlobalColorMap");
const CFStringRef kCGImagePropertyGIFImageColorMap = CFSTR("ImageColorMap");

const CFStringRef kCGImagePropertyIPTCDictionary = CFSTR("{IPTC}");
const CFStringRef kCGImagePropertyIPTCKeywords = CFSTR("Keywords");

const CFStringRef kCGImagePropertyHasAlpha = CFSTR("HasAlpha");
const CFStringRef kCGImagePropertyProfileName = CFSTR("ProfileName"); // guessed value

const CFStringRef kCGImagePropertyAPNGDelayTime = CFSTR("DelayTime");
const CFStringRef kCGImagePropertyAPNGLoopCount = CFSTR("LoopCount");
const CFStringRef kCGImagePropertyAPNGUnclampedDelayTime = CFSTR("UnclampedDelayTime");

const CFStringRef kCGImageMetadataNamespaceExif = CFSTR("http://ns.adobe.com/exif/1.0/");
const CFStringRef kCGImageMetadataPrefixExif = CFSTR("exif");
const CFStringRef kCGImagePropertyPNGAuthor = CFSTR("Author");
const CFStringRef kCGImagePropertyPNGDescription = CFSTR("Description");

// The documentation names these keys but not their strings. The strings were
// read from the constants on macOS 26.7.3: a dictionary key is the key name
// without its kCGImageProperty<Dictionary> prefix, a dictionary is "{Name}",
// and the IPTC Ext keys drop "Ext" and "ExtLocation".
// Test: tests/src/imageio_property_names.c
const CFStringRef kCGImagePropertyWidth = CFSTR("Width");
const CFStringRef kCGImagePropertyHeight = CFSTR("Height");
const CFStringRef kCGImagePropertyDepth = CFSTR("Depth");
const CFStringRef kCGImagePropertyPixelFormat = CFSTR("PixelFormat");
const CFStringRef kCGImagePropertyColorModel = CFSTR("ColorModel");
const CFStringRef kCGImagePropertyColorModelRGB = CFSTR("RGB");
const CFStringRef kCGImagePropertyColorModelGray = CFSTR("Gray");
const CFStringRef kCGImagePropertyColorModelCMYK = CFSTR("CMYK");
const CFStringRef kCGImagePropertyGPSDictionary = CFSTR("{GPS}");
const CFStringRef kCGImagePropertyGPSLatitude = CFSTR("Latitude");
const CFStringRef kCGImagePropertyGPSLatitudeRef = CFSTR("LatitudeRef");
const CFStringRef kCGImagePropertyGPSLongitude = CFSTR("Longitude");
const CFStringRef kCGImagePropertyGPSLongitudeRef = CFSTR("LongitudeRef");
const CFStringRef kCGImagePropertyExifDateTimeOriginal = CFSTR("DateTimeOriginal");
const CFStringRef kCGImagePropertyExifOffsetTimeOriginal = CFSTR("OffsetTimeOriginal");
const CFStringRef kCGImagePropertyExifUserComment = CFSTR("UserComment");
// The keys of the TIFF and Exif tags they hold (TIFF 6.0 tag ResolutionUnit,
// Exif 2.3 tags PixelXDimension and PixelYDimension), and the WebP
// dictionary, named like the other format dictionaries ("{GIF}", "{PNG}").
// Inferred from that naming, not read on macOS.
const CFStringRef kCGImagePropertyTIFFResolutionUnit = CFSTR("ResolutionUnit");
const CFStringRef kCGImagePropertyExifPixelXDimension = CFSTR("PixelXDimension");
const CFStringRef kCGImagePropertyExifPixelYDimension = CFSTR("PixelYDimension");
const CFStringRef kCGImagePropertyWebPDictionary = CFSTR("{WebP}");
const CFStringRef kCGImagePropertyHEICSDictionary = CFSTR("{HEICS}");
const CFStringRef kCGImagePropertyHEICSDelayTime = CFSTR("DelayTime");
const CFStringRef kCGImagePropertyHEICSUnclampedDelayTime = CFSTR("UnclampedDelayTime");
const CFStringRef kCGImagePropertyIPTCCity = CFSTR("City");
const CFStringRef kCGImagePropertyIPTCCredit = CFSTR("Credit");
const CFStringRef kCGImagePropertyIPTCSubLocation = CFSTR("SubLocation");
const CFStringRef kCGImagePropertyIPTCExtDigitalSourceType = CFSTR("DigitalSourceType");
const CFStringRef kCGImagePropertyIPTCExtLocationGPSAltitude = CFSTR("GPSAltitude");
const CFStringRef kCGImagePropertyIPTCExtLocationGPSLatitude = CFSTR("GPSLatitude");
const CFStringRef kCGImagePropertyIPTCExtLocationGPSLongitude = CFSTR("GPSLongitude");
const CFStringRef kCGImagePropertyTIFFArtist = CFSTR("Artist");
const CFStringRef kCGImagePropertyTIFFCopyright = CFSTR("Copyright");
const CFStringRef kCGImagePropertyTIFFDocumentName = CFSTR("DocumentName");
const CFStringRef kCGImagePropertyTIFFImageDescription = CFSTR("ImageDescription");
const CFStringRef kCGImagePropertyMakerAppleDictionary = CFSTR("{MakerApple}");

// The documentation names these keys but not their strings. The values follow
// the naming convention of the constants above (a dictionary key is the key
// name without its kCGImageProperty<Dictionary> prefix, a dictionary is
// "{Name}") and were confirmed by printing the constants through the public
// API on macOS 26.7.3 and 10.14.4 (black-box observation).
// Test: tests/src/imageio_property_keys.c
const CFStringRef kCGImagePropertyExifDateTimeDigitized = CFSTR("DateTimeDigitized");
const CFStringRef kCGImagePropertyIPTCDateCreated = CFSTR("DateCreated");
const CFStringRef kCGImagePropertyIPTCDigitalCreationDate = CFSTR("DigitalCreationDate");
const CFStringRef kCGImagePropertyRawDictionary = CFSTR("{Raw}");
const CFStringRef kCGImagePropertyTIFFDateTime = CFSTR("DateTime");

// The documentation names these two keys of the {Exif} dictionary but not their
// strings. macOS 26.7.3 and 10.14.4 report the Exif tag names ExposureTime and
// ISOSpeedRatings, as for the neighbouring Exif keys (black-box observation of the
// exported constants).
// Test: tests/src/imageio_exif_exposure_iso.c
const CFStringRef kCGImagePropertyExifExposureTime = CFSTR("ExposureTime");
const CFStringRef kCGImagePropertyExifISOSpeedRatings = CFSTR("ISOSpeedRatings");

// JFIF dictionary and property keys, and PNG physical pixel density keys.
// Values follow the ImageIO property naming convention and match Onyx2D's
// O2EXIFDecoder.m ("{JFIF}", "JFIFVersion", "XDensity", "YDensity",
// "DensityUnit").
// Test: tests/src/imageio_properties.c
const CFStringRef kCGImagePropertyJFIFDictionary = CFSTR("{JFIF}");
const CFStringRef kCGImagePropertyJFIFVersion = CFSTR("JFIFVersion");
const CFStringRef kCGImagePropertyJFIFXDensity = CFSTR("XDensity");
const CFStringRef kCGImagePropertyJFIFYDensity = CFSTR("YDensity");
const CFStringRef kCGImagePropertyJFIFDensityUnit = CFSTR("DensityUnit");
const CFStringRef kCGImagePropertyJFIFIsProgressive = CFSTR("IsProgressive");

const CFStringRef kCGImagePropertyPNGXPixelsPerMeter = CFSTR("XPixelsPerMeter");
const CFStringRef kCGImagePropertyPNGYPixelsPerMeter = CFSTR("YPixelsPerMeter");

// "Compression" is the TIFF 6.0 name of tag 259. The TGA values are inferred from
// the naming of "{GIF}"/"{PNG}" and of the keys above, not observed on macOS; the
// TGA format has no Compression field, so TGACompression is the weakest guess.
// Test: tests/src/imageio_tga_tiff_keys.c
const CFStringRef kCGImagePropertyTGADictionary = CFSTR("{TGA}");
const CFStringRef kCGImagePropertyTGACompression = CFSTR("Compression");
const CFStringRef kCGImagePropertyTIFFCompression = CFSTR("Compression");

// Exported by macOS and imported by Mac apps. The values were read by calling
// dlsym on each constant; nothing here acts on these keys yet.
// Test: tests/src/imageio_property_names.c
const CFStringRef kCGImagePropertyASTCBlockSize = CFSTR("kCGImagePropertyASTCBlockSize");
const CFStringRef kCGImagePropertyASTCEncoder = CFSTR("kCGImagePropertyASTCEncoder");
const CFStringRef kCGImagePropertyAuxiliaryData = CFSTR("AuxiliaryData");
const CFStringRef kCGImagePropertyAuxiliaryDataType = CFSTR("AuxiliaryDataType");
const CFStringRef kCGImagePropertyBytesPerRow = CFSTR("BytesPerRow");
const CFStringRef kCGImagePropertyColorModelLab = CFSTR("Lab");
const CFStringRef kCGImagePropertyEncoder = CFSTR("kCGImagePropertyEncoder");
const CFStringRef kCGImagePropertyFileContentsDictionary = CFSTR("{FileContents}");
const CFStringRef kCGImagePropertyImages = CFSTR("Images");
const CFStringRef kCGImagePropertyIPTCFixtureIdentifier = CFSTR("FixtureIdentifier");
const CFStringRef kCGImagePropertyIsFloat = CFSTR("IsFloat");
const CFStringRef kCGImagePropertyIsIndexed = CFSTR("IsIndexed");
const CFStringRef kCGImagePropertyPNGCompressionFilter = CFSTR("kCGImagePropertyPNGCompressionFilter");
