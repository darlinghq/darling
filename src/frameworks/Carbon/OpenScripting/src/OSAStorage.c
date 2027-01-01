/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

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

/*
 The OSA calls that OpenScripting implements on top of the component calls
 (OSACalls.c): the storage type trailer of script data (OSAComp.h), script
 files, and the source and display text as CFAttributedStrings.
*/

#include <OpenScripting/OpenScripting.h>
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

// ---- the storage type trailer ----

// The trailer that ends generic storage data names the component that owns it: the component subtype, a version (1), the length of
// the trailer, and a marker. Black-box observation on macOS 26.7.3 (tests/src/openscripting_storage_type.c pins all of this):
// - OSAAddStorageType replaces a trailer that is there, appends a padding byte to data of odd length and then gives the trailer the
//   length 13 (12 otherwise), and fails with errAENotAEDesc for data that is left empty;
// - OSAGetStorageType and OSARemoveStorageType recognize a trailer only in data of even length with version 1 and the marker, and
//   fail with errOSABadStorageType otherwise; OSARemoveStorageType removes as many bytes as the trailer's length says.
enum {
	kTrailerSize = 12,
	kTrailerVersion = 1,
	kTrailerMarker = 0xfadedeadU,
};

static UInt32 readBig32(const unsigned char* p)
{
	return ((UInt32) p[0] << 24) | ((UInt32) p[1] << 16) | ((UInt32) p[2] << 8) | p[3];
}

static UInt16 readBig16(const unsigned char* p)
{
	return (UInt16) ((p[0] << 8) | p[1]);
}

static void writeBig32(unsigned char* p, UInt32 v)
{
	p[0] = v >> 24;
	p[1] = v >> 16;
	p[2] = v >> 8;
	p[3] = v;
}

// The type and length of the trailer of the data, or false when it has none
static Boolean findTrailer(AEDataStorage scriptData, DescType* type, Size* length)
{
	if (scriptData == NULL || *scriptData == NULL)
		return false;
	Size size = GetHandleSize((Handle) scriptData);
	// QUIRK: a trailer is recognized only in data of even length. Not documented. Evidence: black-box observation on macOS 26.7.3
	// (tier 2): the same 12 bytes end 16 bytes of data that OSAGetStorageType accepts and 17 bytes that it refuses with
	// errOSABadStorageType. Test: test_quirk_trailer_needs_even_length in tests/src/openscripting_storage_type.c.
	if (size < kTrailerSize || (size & 1))
		return false;
	const unsigned char* end = (const unsigned char*) *scriptData + size;
	if (readBig32(end - 4) != kTrailerMarker || readBig16(end - 8) != kTrailerVersion)
		return false;
	Size trailerLength = readBig16(end - 6);
	if (trailerLength > size)
		return false;
	*type = readBig32(end - kTrailerSize);
	*length = trailerLength;
	return true;
}

OSErr OSAGetStorageType(AEDataStorage scriptData, DescType* dscType)
{
	DescType type;
	Size length;
	if (!findTrailer(scriptData, &type, &length))
		return errOSABadStorageType;
	if (dscType)
		*dscType = type;
	return noErr;
}

OSErr OSARemoveStorageType(AEDataStorage scriptData)
{
	DescType type;
	Size length;
	if (!findTrailer(scriptData, &type, &length))
		return errOSABadStorageType;
	SetHandleSize((Handle) scriptData, GetHandleSize((Handle) scriptData) - length);
	return MemError();
}

OSErr OSAAddStorageType(AEDataStorage scriptData, DescType dscType)
{
	if (scriptData == NULL || *scriptData == NULL)
		return errAENotAEDesc;
	OSARemoveStorageType(scriptData);

	Size size = GetHandleSize((Handle) scriptData);
	if (size == 0)
		return errAENotAEDesc;
	Size padding = size & 1;
	SetHandleSize((Handle) scriptData, size + padding + kTrailerSize);
	OSErr err = MemError();
	if (err != noErr)
		return err;

	unsigned char* p = (unsigned char*) *scriptData + size;
	if (padding)
		*p++ = 0;
	writeBig32(p, dscType);
	p[4] = 0;
	p[5] = kTrailerVersion;
	p[6] = 0;
	p[7] = (unsigned char) (kTrailerSize + padding);
	writeBig32(p + 8, kTrailerMarker);
	return noErr;
}

// ---- script files ----

// The script data of a file: its data fork, or the first 'scpt' resource of its resource fork when the data fork is empty (scripts
// that classic Mac OS saved)
static OSAError readScriptFile(const FSRef* file, AEDesc* data)
{
	UInt8 path[PATH_MAX];
	if (file == NULL || FSRefMakePath(file, path, sizeof(path)) != noErr)
		return fnfErr;

	int fd = open((const char*) path, O_RDONLY);
	if (fd < 0)
		return errno == ENOENT ? fnfErr : ioErr;

	struct stat st;
	if (fstat(fd, &st) != 0) {
		close(fd);
		return ioErr;
	}
	OSAError err = noErr;
	if (st.st_size > 0) {
		void* bytes = malloc(st.st_size);
		if (bytes == NULL) {
			close(fd);
			return memFullErr;
		}
		ssize_t done = 0;
		while (done < st.st_size) {
			ssize_t n = read(fd, (char*) bytes + done, st.st_size - done);
			if (n < 0 && errno == EINTR)
				continue;
			if (n <= 0)
				break;
			done += n;
		}
		if (done == st.st_size)
			err = AECreateDesc(typeOSAGenericStorage, bytes, st.st_size, data);
		else
			err = ioErr;
		free(bytes);
		close(fd);
		return err;
	}
	close(fd);

	ResFileRefNum saved = CurResFile();
	ResFileRefNum ref = FSOpenResFile(file, fsRdPerm);
	if (ref == kResFileNotOpened)
		return errOSABadStorageType;
	UseResFile(ref);
	Handle h = Get1IndResource(kOSAScriptResourceType, 1);
	if (h != NULL) {
		HLock(h);
		err = AECreateDesc(typeOSAGenericStorage, *h, GetHandleSize(h), data);
		HUnlock(h);
	} else {
		err = errOSABadStorageType;
	}
	CloseResFile(ref);
	UseResFile(saved);
	return err;
}

static OSAError writeScriptFile(const FSRef* file, const AEDesc* data)
{
	UInt8 path[PATH_MAX];
	if (file == NULL || FSRefMakePath(file, path, sizeof(path)) != noErr)
		return fnfErr;

	Size size = AEGetDescDataSize(data);
	void* bytes = malloc(size > 0 ? size : 1);
	if (bytes == NULL)
		return memFullErr;
	OSAError err = AEGetDescData(data, bytes, size);
	if (err != noErr) {
		free(bytes);
		return err;
	}

	int fd = open((const char*) path, O_WRONLY | O_TRUNC);
	if (fd < 0) {
		free(bytes);
		return errno == EACCES ? permErr : ioErr;
	}
	ssize_t done = 0;
	while (done < size) {
		ssize_t n = write(fd, (const char*) bytes + done, size - done);
		if (n < 0 && errno == EINTR)
			continue;
		if (n <= 0)
			break;
		done += n;
	}
	free(bytes);
	if (close(fd) != 0 || done != size)
		return ioErr;
	return noErr;
}

OSAError OSALoadFile(ComponentInstance scriptingComponent, const FSRef* scriptFile, Boolean* storable, SInt32 modeFlags, OSAID* resultingScriptID)
{
	AEDesc data;
	AEInitializeDesc(&data);
	OSAError err = readScriptFile(scriptFile, &data);
	if (err != noErr)
		return err;
	err = OSALoad(scriptingComponent, &data, modeFlags, resultingScriptID);
	AEDisposeDesc(&data);
	// OSAStoreFile writes the data fork, which holds every script that can be loaded
	if (storable)
		*storable = (err == noErr);
	return err;
}

OSAError OSAStoreFile(ComponentInstance scriptingComponent, OSAID scriptID, DescType desiredType, SInt32 modeFlags, const FSRef* scriptFile)
{
	AEDesc data;
	AEInitializeDesc(&data);
	OSAError err = OSAStore(scriptingComponent, scriptID, desiredType, modeFlags, &data);
	if (err != noErr)
		return err;
	err = writeScriptFile(scriptFile, &data);
	AEDisposeDesc(&data);
	return err;
}

OSAError OSALoadExecuteFile(ComponentInstance scriptingComponent, const FSRef* scriptFile, OSAID contextID, SInt32 modeFlags, OSAID* resultingScriptValueID)
{
	AEDesc data;
	AEInitializeDesc(&data);
	OSAError err = readScriptFile(scriptFile, &data);
	if (err != noErr)
		return err;
	err = OSALoadExecute(scriptingComponent, &data, contextID, modeFlags, resultingScriptValueID);
	AEDisposeDesc(&data);
	return err;
}

OSAError OSADoScriptFile(ComponentInstance scriptingComponent, const FSRef* scriptFile, OSAID contextID, DescType desiredType, SInt32 modeFlags, AEDesc* resultingText)
{
	OSAID script = kOSANullScript, value = kOSANullScript;
	OSAError err = OSALoadFile(scriptingComponent, scriptFile, NULL, modeFlags, &script);
	if (err != noErr)
		return err;
	err = OSAExecute(scriptingComponent, script, contextID, modeFlags, &value);
	OSADispose(scriptingComponent, script);
	if (err == errOSAScriptError) {
		OSAScriptError(scriptingComponent, kOSAErrorMessage, desiredType, resultingText);
		return err;
	}
	if (err != noErr)
		return err;
	if (value == kOSANullScript)
		return AECreateDesc(desiredType, NULL, 0, resultingText);
	err = OSADisplay(scriptingComponent, value, desiredType, modeFlags, resultingText);
	OSADispose(scriptingComponent, value);
	return err;
}

// ---- text as CFAttributedStrings ----

// The text of a descriptor of typeUnicodeText (UTF-16 in the host's byte order), without attributes
static OSAError attributedString(AEDesc* text, CFAttributedStringRef* result)
{
	Size size = AEGetDescDataSize(text);
	UniChar* chars = (UniChar*) malloc(size > 0 ? size : 1);
	if (chars == NULL)
		return memFullErr;
	OSAError err = AEGetDescData(text, chars, size);
	if (err == noErr) {
		CFStringRef string = CFStringCreateWithCharacters(NULL, chars, size / sizeof(UniChar));
		*result = string ? CFAttributedStringCreate(NULL, string, NULL) : NULL;
		if (string)
			CFRelease(string);
		if (*result == NULL)
			err = memFullErr;
	}
	free(chars);
	return err;
}

OSAError OSACopySourceString(ComponentInstance scriptingComponent, OSAID scriptID, SInt32 modeFlags, CFAttributedStringRef* result)
{
	if (result == NULL)
		return paramErr;
	*result = NULL;
	AEDesc text;
	AEInitializeDesc(&text);
	OSAError err = OSAGetSource(scriptingComponent, scriptID, typeUnicodeText, &text);
	if (err == noErr)
		err = attributedString(&text, result);
	AEDisposeDesc(&text);
	return err;
}

OSAError OSACopyDisplayString(ComponentInstance scriptingComponent, OSAID scriptID, SInt32 modeFlags, CFAttributedStringRef* result)
{
	if (result == NULL)
		return paramErr;
	*result = NULL;
	AEDesc text;
	AEInitializeDesc(&text);
	OSAError err = OSADisplay(scriptingComponent, scriptID, typeUnicodeText, modeFlags, &text);
	if (err == noErr)
		err = attributedString(&text, result);
	AEDisposeDesc(&text);
	return err;
}
