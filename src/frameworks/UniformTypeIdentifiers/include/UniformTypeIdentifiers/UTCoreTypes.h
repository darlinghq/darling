/*
 This file is part of Darling.

 Copyright (C) 2023 Darling Team

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#ifndef _UNIFORMTYPEIDENTIFIERS_UTCORETYPES_H_
#define _UNIFORMTYPEIDENTIFIERS_UTCORETYPES_H_

#import <UniformTypeIdentifiers/UTType.h>

NS_ASSUME_NONNULL_BEGIN

// The built-in types, set when the framework loads. Their declarations come from the type database of LaunchServices.
extern UTType *const UTType3DContent;
extern UTType *const UTTypeAHAP API_AVAILABLE(macos(14.0), ios(17.0), tvos(17.0), watchos(10.0), visionos(1.0));
extern UTType *const UTTypeAIFF;
extern UTType *const UTTypeAliasFile;
extern UTType *const UTTypeAppleArchive;
extern UTType *const UTTypeAppleProtectedMPEG4Audio;
extern UTType *const UTTypeAppleProtectedMPEG4Video;
extern UTType *const UTTypeAppleScript;
extern UTType *const UTTypeApplication;
extern UTType *const UTTypeApplicationBundle;
extern UTType *const UTTypeApplicationExtension;
extern UTType *const UTTypeArchive;
extern UTType *const UTTypeARReferenceObject;
extern UTType *const UTTypeAssemblyLanguageSource;
extern UTType *const UTTypeAudio;
extern UTType *const UTTypeAudiovisualContent;
extern UTType *const UTTypeAVI;
extern UTType *const UTTypeBinaryPropertyList;
extern UTType *const UTTypeBMP;
extern UTType *const UTTypeBookmark;
extern UTType *const UTTypeBundle;
extern UTType *const UTTypeBZ2;
extern UTType *const UTTypeCalendarEvent;
extern UTType *const UTTypeCHeader;
extern UTType *const UTTypeCommaSeparatedText;
extern UTType *const UTTypeCompositeContent;
extern UTType *const UTTypeContact;
extern UTType *const UTTypeContent;
extern UTType *const UTTypeCPlusPlusHeader;
extern UTType *const UTTypeCPlusPlusSource;
extern UTType *const UTTypeCSource;
extern UTType *const UTTypeCSS API_AVAILABLE(macos(15.0), ios(18.0), tvos(18.0), watchos(11.0), visionos(2.0));
extern UTType *const UTTypeData;
extern UTType *const UTTypeDatabase;
extern UTType *const UTTypeDelimitedText;
extern UTType *const UTTypeDirectory;
extern UTType *const UTTypeDiskImage;
extern UTType *const UTTypeDNG API_AVAILABLE(macos(15.0), ios(18.0), tvos(18.0), watchos(11.0), visionos(2.0));
extern UTType *const UTTypeEmailMessage;
extern UTType *const UTTypeEPUB;
extern UTType *const UTTypeEXE;
extern UTType *const UTTypeExecutable;
extern UTType *const UTTypeEXR API_AVAILABLE(macos(15.0), ios(18.0), tvos(18.0), watchos(11.0), visionos(2.0));
extern UTType *const UTTypeFileURL;
extern UTType *const UTTypeFlatRTFD;
extern UTType *const UTTypeFolder;
extern UTType *const UTTypeFont;
extern UTType *const UTTypeFramework;
extern UTType *const UTTypeGeoJSON API_AVAILABLE(macos(15.0), ios(18.0), tvos(18.0), watchos(11.0), visionos(2.0));
extern UTType *const UTTypeGIF;
extern UTType *const UTTypeGZIP;
extern UTType *const UTTypeHEIC;
extern UTType *const UTTypeHEICS API_AVAILABLE(macos(15.0), ios(18.0), tvos(18.0), watchos(11.0), visionos(2.0));
extern UTType *const UTTypeHEIF;
extern UTType *const UTTypeHTML;
extern UTType *const UTTypeICNS;
extern UTType *const UTTypeICO;
extern UTType *const UTTypeImage;
extern UTType *const UTTypeInternetLocation;
extern UTType *const UTTypeInternetShortcut;
extern UTType *const UTTypeItem;
extern UTType *const UTTypeJavaScript;
extern UTType *const UTTypeJPEG;
extern UTType *const UTTypeJPEGXL API_AVAILABLE(macos(15.2), ios(18.2), tvos(18.2), watchos(11.2), visionos(2.2));
extern UTType *const UTTypeJSON;
extern UTType *const UTTypeLivePhoto;
extern UTType *const UTTypeLinkPresentationMetadata API_AVAILABLE(macos(15.0), ios(18.0), tvos(18.0), watchos(11.0), visionos(2.0));
extern UTType *const UTTypeLog;
extern UTType *const UTTypeM3UPlaylist;
extern UTType *const UTTypeMakefile;
extern UTType *const UTTypeMessage;
extern UTType *const UTTypeMIDI;
extern UTType *const UTTypeMountPoint;
extern UTType *const UTTypeMovie;
extern UTType *const UTTypeMP3;
extern UTType *const UTTypeMPEG;
extern UTType *const UTTypeMPEG2TransportStream;
extern UTType *const UTTypeMPEG2Video;
extern UTType *const UTTypeMPEG4Audio;
extern UTType *const UTTypeMPEG4Movie;
extern UTType *const UTTypeObjectiveCPlusPlusSource;
extern UTType *const UTTypeObjectiveCSource;
extern UTType *const UTTypeOSAScript;
extern UTType *const UTTypeOSAScriptBundle;
extern UTType *const UTTypePackage;
extern UTType *const UTTypePDF;
extern UTType *const UTTypePerlScript;
extern UTType *const UTTypePHPScript;
extern UTType *const UTTypePKCS12;
extern UTType *const UTTypePlainText;
extern UTType *const UTTypePlaylist;
extern UTType *const UTTypePluginBundle;
extern UTType *const UTTypePNG;
extern UTType *const UTTypePresentation;
extern UTType *const UTTypePropertyList;
extern UTType *const UTTypePythonScript;
extern UTType *const UTTypeQuickLookGenerator;
extern UTType *const UTTypeQuickTimeMovie;
extern UTType *const UTTypeRAWImage;
extern UTType *const UTTypeRealityFile;
extern UTType *const UTTypeResolvable;
extern UTType *const UTTypeRTF;
extern UTType *const UTTypeRTFD;
extern UTType *const UTTypeRubyScript;
extern UTType *const UTTypeSceneKitScene;
extern UTType *const UTTypeScript;
extern UTType *const UTTypeShellScript;
extern UTType *const UTTypeSourceCode;
extern UTType *const UTTypeSpotlightImporter;
extern UTType *const UTTypeSpreadsheet;
extern UTType *const UTTypeSVG;
extern UTType *const UTTypeSwiftSource;
extern UTType *const UTTypeSymbolicLink;
extern UTType *const UTTypeSystemPreferencesPane;
extern UTType *const UTTypeTabSeparatedText;
extern UTType *const UTTypeTarArchive API_AVAILABLE(macos(15.0), ios(18.0), tvos(18.0), watchos(11.0), visionos(2.0));
extern UTType *const UTTypeText;
extern UTType *const UTTypeTIFF;
extern UTType *const UTTypeToDoItem;
extern UTType *const UTTypeUnixExecutable;
extern UTType *const UTTypeURL;
extern UTType *const UTTypeURLBookmarkData;
extern UTType *const UTTypeUSD;
extern UTType *const UTTypeUSDZ;
extern UTType *const UTTypeUTF16ExternalPlainText;
extern UTType *const UTTypeUTF16PlainText;
extern UTType *const UTTypeUTF8PlainText;
extern UTType *const UTTypeUTF8TabSeparatedText;
extern UTType *const UTTypeVCard;
extern UTType *const UTTypeVideo;
extern UTType *const UTTypeVolume;
extern UTType *const UTTypeWAV;
extern UTType *const UTTypeWebArchive;
extern UTType *const UTTypeWebP;
extern UTType *const UTTypeX509Certificate;
extern UTType *const UTTypeXML;
extern UTType *const UTTypeXMLPropertyList;
extern UTType *const UTTypeXPCService;
extern UTType *const UTTypeYAML;
extern UTType *const UTTypeZIP;

NS_ASSUME_NONNULL_END

#endif
