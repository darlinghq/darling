/* Copyright (c) 2008 Christopher J. W. Lloyd

Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the "Software"), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE. */

#include <CoreFoundation/CoreFoundation.h>
#include <ImageIO/CGImageProperties.h>

// The strings are the ones Apple's library holds, read with dlsym.
// Test: tests/src/imageio_format_constants.m
const CFStringRef kCGImagePropertyPNGChromaticities = CFSTR("Chromaticities");
const CFStringRef kCGImagePropertyPNGComment = CFSTR("Comment");
const CFStringRef kCGImagePropertyPNGCopyright = CFSTR("Copyright");
const CFStringRef kCGImagePropertyPNGCreationTime = CFSTR("Creation Time");
const CFStringRef kCGImagePropertyPNGDisclaimer = CFSTR("Disclaimer");
const CFStringRef kCGImagePropertyPNGInterlaceType = CFSTR("InterlaceType");
const CFStringRef kCGImagePropertyPNGModificationTime = CFSTR("ModificationTime");
const CFStringRef kCGImagePropertyPNGPixelsAspectRatio = CFSTR("PixelAspectRatio");
const CFStringRef kCGImagePropertyPNGSoftware = CFSTR("Software");
const CFStringRef kCGImagePropertyPNGSource = CFSTR("Source");
const CFStringRef kCGImagePropertyPNGTitle = CFSTR("Title");
const CFStringRef kCGImagePropertyPNGTransparency = CFSTR("kCGImagePropertyPNGTransparency");
const CFStringRef kCGImagePropertyPNGWarning = CFSTR("Warning");
const CFStringRef kCGImagePropertyPNGsRGBIntent = CFSTR("sRGBIntent");
const CFStringRef kCGImagePropertyTIFFHostComputer = CFSTR("HostComputer");
const CFStringRef kCGImagePropertyTIFFMake = CFSTR("Make");
const CFStringRef kCGImagePropertyTIFFModel = CFSTR("Model");
const CFStringRef kCGImagePropertyTIFFPhotometricInterpretation = CFSTR("PhotometricInterpretation");
const CFStringRef kCGImagePropertyTIFFPrimaryChromaticities = CFSTR("PrimaryChromaticities");
const CFStringRef kCGImagePropertyTIFFSoftware = CFSTR("Software");
const CFStringRef kCGImagePropertyTIFFTileLength = CFSTR("TileLength");
const CFStringRef kCGImagePropertyTIFFTileWidth = CFSTR("TileWidth");
const CFStringRef kCGImagePropertyTIFFTransferFunction = CFSTR("TransferFunction");
const CFStringRef kCGImagePropertyTIFFWhitePoint = CFSTR("WhitePoint");
const CFStringRef kCGImagePropertyTIFFXPosition = CFSTR("XPosition");
const CFStringRef kCGImagePropertyTIFFYPosition = CFSTR("YPosition");
const CFStringRef kCGImageProperty8BIMDictionary = CFSTR("{8BIM}");
const CFStringRef kCGImageProperty8BIMLayerNames = CFSTR("LayerNames");
const CFStringRef kCGImageProperty8BIMVersion = CFSTR("Version");
const CFStringRef kCGImagePropertyAPNGCanvasPixelHeight = CFSTR("CanvasPixelHeight");
const CFStringRef kCGImagePropertyAPNGCanvasPixelWidth = CFSTR("CanvasPixelWidth");
const CFStringRef kCGImagePropertyAPNGFrameInfoArray = CFSTR("FrameInfo");
const CFStringRef kCGImagePropertyAVISDictionary = CFSTR("{AVIS}");
const CFStringRef kCGImagePropertyGIFCanvasPixelHeight = CFSTR("CanvasPixelHeight");
const CFStringRef kCGImagePropertyGIFCanvasPixelWidth = CFSTR("CanvasPixelWidth");
const CFStringRef kCGImagePropertyGIFFrameInfoArray = CFSTR("FrameInfo");
const CFStringRef kCGImagePropertyHEICSCanvasPixelHeight = CFSTR("CanvasPixelHeight");
const CFStringRef kCGImagePropertyHEICSCanvasPixelWidth = CFSTR("CanvasPixelWidth");
const CFStringRef kCGImagePropertyHEICSFrameInfoArray = CFSTR("FrameInfo");
const CFStringRef kCGImagePropertyHEICSLoopCount = CFSTR("LoopCount");
const CFStringRef kCGImagePropertyHEIFDictionary = CFSTR("{HEIF}");
const CFStringRef kCGImagePropertyOpenEXRAspectRatio = CFSTR("AspectRatio");
const CFStringRef kCGImagePropertyOpenEXRCompression = CFSTR("Compression");
const CFStringRef kCGImagePropertyOpenEXRDictionary = CFSTR("{EXR}");
const CFStringRef kCGImagePropertyWebPCanvasPixelHeight = CFSTR("CanvasPixelHeight");
const CFStringRef kCGImagePropertyWebPCanvasPixelWidth = CFSTR("CanvasPixelWidth");
const CFStringRef kCGImagePropertyWebPDelayTime = CFSTR("DelayTime");
const CFStringRef kCGImagePropertyWebPFrameInfoArray = CFSTR("FrameInfo");
const CFStringRef kCGImagePropertyWebPLoopCount = CFSTR("LoopCount");
const CFStringRef kCGImagePropertyWebPUnclampedDelayTime = CFSTR("UnclampedDelayTime");
const CFStringRef kCGImagePropertyASTCBlockSize4x4 = CFSTR("kCGImagePropertyASTCBlockSize4x4");
const CFStringRef kCGImagePropertyASTCBlockSize8x8 = CFSTR("kCGImagePropertyASTCBlockSize8x8");
const CFStringRef kCGImagePropertyBCEncoder = CFSTR("kCGImagePropertyBCEncoder");
const CFStringRef kCGImagePropertyBCFormat = CFSTR("kCGImagePropertyBCFormat");
const CFStringRef kCGImagePropertyFileSize = CFSTR("FileSize");
const CFStringRef kCGImagePropertyGroupImageBaseline = CFSTR("GroupImageBaseline");
const CFStringRef kCGImagePropertyGroupImageDisparityAdjustment = CFSTR("GroupImageDisparityAdjustment");
const CFStringRef kCGImagePropertyGroupImageIndexLeft = CFSTR("GroupImageIndexLeft");
const CFStringRef kCGImagePropertyGroupImageIndexMonoscopic = CFSTR("GroupImageIndexMonoscopic");
const CFStringRef kCGImagePropertyGroupImageIndexRight = CFSTR("GroupImageIndexRight");
const CFStringRef kCGImagePropertyGroupImageIsAlternateImage = CFSTR("GroupImageIsAlternateImage");
const CFStringRef kCGImagePropertyGroupImageIsLeftImage = CFSTR("GroupImageIsLeftImage");
const CFStringRef kCGImagePropertyGroupImageIsMonoscopicImage = CFSTR("GroupImageIsMonoscopicImage");
const CFStringRef kCGImagePropertyGroupImageIsRightImage = CFSTR("GroupImageIsRightImage");
const CFStringRef kCGImagePropertyGroupImageStereoAggressors = CFSTR("GroupImageStereoAggressors");
const CFStringRef kCGImagePropertyGroupImagesAlternate = CFSTR("GroupImages");
const CFStringRef kCGImagePropertyGroupIndex = CFSTR("GroupIndex");
const CFStringRef kCGImagePropertyGroupMonoscopicImageLocation = CFSTR("GroupImageIndexMonoscopicImageLocation");
const CFStringRef kCGImagePropertyGroupType = CFSTR("GroupType");
const CFStringRef kCGImagePropertyGroupTypeAlternate = CFSTR("Alternate");
const CFStringRef kCGImagePropertyGroupTypeStereoPair = CFSTR("StereoPair");
const CFStringRef kCGImagePropertyGroups = CFSTR("{Groups}");
const CFStringRef kCGImagePropertyImageCount = CFSTR("ImageCount");
const CFStringRef kCGImagePropertyImageIndex = CFSTR("ImageIndex");
const CFStringRef kCGImagePropertyNamedColorSpace = CFSTR("NamedColorSpace");
const CFStringRef kCGImagePropertyPVREncoder = CFSTR("kCGImagePropertyPVREncoder");
const CFStringRef kCGImagePropertyPrimaryImage = CFSTR("PrimaryImage");
const CFStringRef kCGImagePropertyThumbnailImages = CFSTR("ThumbnailImages");
const CFStringRef kCFErrorDomainCGImageMetadata = CFSTR("kCFErrorDomainCGImageMetadata");
const CFStringRef kCGImageMetadataEnumerateRecursively = CFSTR("kCGImageMetadataEnumerateRecursively");
const CFStringRef kCGImageMetadataNamespaceDublinCore = CFSTR("http://purl.org/dc/elements/1.1/");
const CFStringRef kCGImageMetadataNamespaceExifAux = CFSTR("http://ns.adobe.com/exif/1.0/aux/");
const CFStringRef kCGImageMetadataNamespaceExifEX = CFSTR("http://cipa.jp/exif/1.0/");
const CFStringRef kCGImageMetadataNamespaceIPTCCore = CFSTR("http://iptc.org/std/Iptc4xmpCore/1.0/xmlns/");
const CFStringRef kCGImageMetadataNamespaceIPTCExtension = CFSTR("http://iptc.org/std/Iptc4xmpExt/2008-02-29/");
const CFStringRef kCGImageMetadataNamespacePhotoshop = CFSTR("http://ns.adobe.com/photoshop/1.0/");
const CFStringRef kCGImageMetadataNamespaceTIFF = CFSTR("http://ns.adobe.com/tiff/1.0/");
const CFStringRef kCGImageMetadataNamespaceXMPBasic = CFSTR("http://ns.adobe.com/xap/1.0/");
const CFStringRef kCGImageMetadataNamespaceXMPRights = CFSTR("http://ns.adobe.com/xap/1.0/rights/");
const CFStringRef kCGImageMetadataPrefixDublinCore = CFSTR("dc");
const CFStringRef kCGImageMetadataPrefixExifAux = CFSTR("aux");
const CFStringRef kCGImageMetadataPrefixExifEX = CFSTR("exifEX");
const CFStringRef kCGImageMetadataPrefixIPTCCore = CFSTR("Iptc4xmpCore");
const CFStringRef kCGImageMetadataPrefixIPTCExtension = CFSTR("Iptc4xmpExt");
const CFStringRef kCGImageMetadataPrefixPhotoshop = CFSTR("photoshop");
const CFStringRef kCGImageMetadataPrefixTIFF = CFSTR("tiff");
const CFStringRef kCGImageMetadataPrefixXMPBasic = CFSTR("xmp");
const CFStringRef kCGImageMetadataPrefixXMPRights = CFSTR("xmpRights");
const CFStringRef kCGImageMetadataShouldExcludeXMP = CFSTR("kCGImageMetadataShouldExcludeXMP");
const CFStringRef kIIOCameraExtrinsics_CoordinateSystemID = CFSTR("CoordinateSystemID");
const CFStringRef kIIOCameraExtrinsics_Position = CFSTR("Position");
const CFStringRef kIIOCameraExtrinsics_Rotation = CFSTR("Rotation");
const CFStringRef kIIOCameraModelType_GenericPinhole = CFSTR("GenericPinhole");
const CFStringRef kIIOCameraModelType_SimplifiedPinhole = CFSTR("SimplifiedPinhole");
const CFStringRef kIIOCameraModel_Intrinsics = CFSTR("Intrinsics");
const CFStringRef kIIOCameraModel_ModelType = CFSTR("ModelType");
const CFStringRef kIIOMetadata_CameraExtrinsicsKey = CFSTR("CameraExtrinsics");
const CFStringRef kIIOMetadata_CameraModelKey = CFSTR("CameraModel");
const CFStringRef kIIOMonoscopicImageLocation_Center = CFSTR("Center");
const CFStringRef kIIOMonoscopicImageLocation_Left = CFSTR("Left");
const CFStringRef kIIOMonoscopicImageLocation_Right = CFSTR("Right");
const CFStringRef kIIOMonoscopicImageLocation_Unspecified = CFSTR("Unspecified");
const CFStringRef kIIOStereoAggressors_Severity = CFSTR("Severity");
const CFStringRef kIIOStereoAggressors_SubTypeURI = CFSTR("SubTypeURI");
const CFStringRef kIIOStereoAggressors_Type = CFSTR("Type");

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
