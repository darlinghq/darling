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

// The volumes of the File Manager: every mounted volume the system lists (the root file system and the disk
// images and other volumes below /Volumes), each with a volume reference number of its own. The list comes from
// getfsstat and the names from getattrlist, the calls that -[NSFileManager mountedVolumeURLsIncludingResourceValuesForKeys:options:]
// and the volume name resource key are built on, so the File Manager and Foundation agree on what a volume is.
// Reference: Inside Macintosh: Files (volumes), Files.h (FSGetVolumeInfo).

#include "FileManagerInternal.h"
#include <CarbonCore/MacErrors.h>
#include <string.h>
#include <sys/attr.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <sys/xattr.h>
#include <darling-dmg/floppy_tracks.h>
#include <mutex>
#include <CoreFoundation/CoreFoundation.h>
#include <dlfcn.h>

namespace
{
	struct KnownVolume
	{
		FSVolumeRefNum vRefNum;
		std::string mountPoint;
		std::string name;
		fsid_t fsid;
		bool readOnly;
		bool floppyChecked = false;  // whether the volume was looked at for a floppy drive
	};

	// A mount that is not a volume (a hidden one, such as the host's file systems below /Volumes/SystemRoot) and the volume that
	// holds it, so that a path on it does not make the list be read again on every call
	struct HiddenMount
	{
		std::string mountPoint;
		fsid_t fsid;
		FSVolumeRefNum vRefNum;
	};

	std::mutex g_volumesLock;
	std::vector<KnownVolume> g_known;
	std::vector<HiddenMount> g_hidden;
	FSVolumeRefNum g_nextRefNum = kBootVolumeRefNum - 1;

	// The floppy drives a classic program sees (fsClassicFloppyDrive)
	struct FloppyDrive
	{
		bool exists;
		FSVolumeRefNum vRefNum;  // 0: no disk in it
		std::string mountPoint;
		fsid_t fsid;
		uint8_t disk[DARLING_FLOPPY_DISK_SIZE];
	};
	FloppyDrive g_floppyDrives[kClassicFloppyDrives];

	// The name getattrlist gives for the mount point; the last component of its path when it gives none
	std::string volumeNameOf(const char* mountPoint)
	{
		struct attrlist request;
		struct
		{
			uint32_t length;
			attrreference_t name;
			char space[NAME_MAX * 3 + 1];
		} reply;

		memset(&request, 0, sizeof(request));
		memset(&reply, 0, sizeof(reply));
		request.bitmapcount = ATTR_BIT_MAP_COUNT;
		request.volattr = ATTR_VOL_INFO | ATTR_VOL_NAME;
		if (getattrlist(mountPoint, &request, &reply, sizeof(reply), 0) == 0 && reply.name.attr_length > 1)
		{
			const char* name = (const char*) &reply.name + reply.name.attr_dataoffset;
			const char* end = (const char*) &reply + sizeof(reply);
			if (name >= (const char*) &reply && name + reply.name.attr_length <= end)
				return std::string(name, strnlen(name, reply.name.attr_length));
		}
		const char* slash = strrchr(mountPoint, '/');
		return slash && slash[1] ? std::string(slash + 1) : std::string(mountPoint);
	}

	bool sameFilesystem(const fsid_t& a, const fsid_t& b)
	{
		return memcmp(&a, &b, sizeof(a)) == 0;
	}

	bool isListed(const struct statfs& sf)
	{
		// The volumes a user is meant to see: the root file system and the mounts that are not hidden (system volumes
		// such as /proc are marked so by the kernel layer)
		return strcmp(sf.f_mntonname, "/") == 0 || !(sf.f_flags & MNT_DONTBROWSE);
	}

	FSVolume makeVolume(const KnownVolume& known, const struct statfs& sf)
	{
		FSVolume v;
		v.vRefNum = known.vRefNum;
		v.mountPoint = known.mountPoint;
		v.name = known.name;
		v.readOnly = known.readOnly;
		v.info = sf;
		return v;
	}

	// Takes the disks of volumes that went away out of the floppy drives and puts a new volume whose image has a floppy's tracks into the
	// first free one
	void updateFloppyDrivesLocked()
	{
		for (FloppyDrive& drive : g_floppyDrives)
		{
			bool there = false;
			for (const KnownVolume& k : g_known)
				there |= k.vRefNum == drive.vRefNum;
			if (!there)
				drive.vRefNum = 0;
		}
		for (KnownVolume& k : g_known)
		{
			if (k.floppyChecked || k.vRefNum == kBootVolumeRefNum)
				continue;
			k.floppyChecked = true;
			uint8_t disk[DARLING_FLOPPY_DISK_SIZE];
			if (getxattr(k.mountPoint.c_str(), DARLING_FLOPPY_DISK_XATTR, disk, sizeof(disk), 0, 0) != (ssize_t) sizeof(disk)
				|| disk[DARLING_FLOPPY_DISK_VERSION] != DARLING_FLOPPY_VERSION)
				continue;
			for (FloppyDrive& drive : g_floppyDrives)
				if (!drive.vRefNum)
				{
					drive.exists = true;
					drive.vRefNum = k.vRefNum;
					drive.mountPoint = k.mountPoint;
					drive.fsid = k.fsid;
					memcpy(drive.disk, disk, sizeof(disk));
					break;
				}
		}
	}

	// Updates the known volumes to the mounts there are now: volumes that went away are forgotten (a volume that is
	// mounted again is a new volume with a new number, as on macOS) and new ones get the next number. Called with the lock held.
	void refreshLocked(std::vector<struct statfs>* current)
	{
		int count = getfsstat(nullptr, 0, MNT_NOWAIT);
		std::vector<struct statfs> mounts(count > 0 ? count + 4 : 0);
		if (count > 0)
			count = getfsstat(mounts.data(), (int) (mounts.size() * sizeof(struct statfs)), MNT_NOWAIT);
		if (count < 0)
			count = 0;
		mounts.resize(count);

		std::vector<KnownVolume> next;
		std::vector<struct statfs> listed;
		for (const struct statfs& sf : mounts)
		{
			if (!isListed(sf))
				continue;
			KnownVolume entry;
			bool found = false;
			for (const KnownVolume& k : g_known)
			{
				if (k.mountPoint == sf.f_mntonname && sameFilesystem(k.fsid, sf.f_fsid))
				{
					entry = k;
					found = true;
					break;
				}
			}
			if (!found)
			{
				const bool root = strcmp(sf.f_mntonname, "/") == 0;
				entry.mountPoint = sf.f_mntonname;
				entry.fsid = sf.f_fsid;
				entry.name = root ? std::string(kBootVolumeName) : volumeNameOf(sf.f_mntonname);
				if (root)
					entry.vRefNum = kBootVolumeRefNum;
				else
				{
					entry.vRefNum = g_nextRefNum;
					// the reference numbers of volumes are negative 16 bit numbers: start over when they run out
					g_nextRefNum = g_nextRefNum <= -0x7000 ? kBootVolumeRefNum - 1 : g_nextRefNum - 1;
				}
			}
			entry.readOnly = (sf.f_flags & MNT_RDONLY) != 0;
			next.push_back(entry);
			listed.push_back(sf);
		}
		// the root file system is always the first volume (the startup volume)
		if (next.empty() || next[0].vRefNum != kBootVolumeRefNum)
		{
			struct statfs sf;
			if (::statfs("/", &sf) == 0)
			{
				KnownVolume root;
				root.vRefNum = kBootVolumeRefNum;
				root.mountPoint = "/";
				root.name = kBootVolumeName;
				root.fsid = sf.f_fsid;
				root.readOnly = (sf.f_flags & MNT_RDONLY) != 0;
				for (size_t i = 0; i < next.size(); i++)
					if (next[i].vRefNum == kBootVolumeRefNum)
					{
						next.erase(next.begin() + i);
						listed.erase(listed.begin() + i);
						break;
					}
				next.insert(next.begin(), root);
				listed.insert(listed.begin(), sf);
			}
		}
		g_known = next;
		g_hidden.clear();
		if (g_fsClassicProgram)
			updateFloppyDrivesLocked();
		if (current)
			*current = listed;
	}
}

bool fsVolumeList(std::vector<FSVolume>& out)
{
	std::lock_guard<std::mutex> lock(g_volumesLock);
	std::vector<struct statfs> current;
	refreshLocked(&current);
	out.clear();
	for (size_t i = 0; i < g_known.size() && i < current.size(); i++)
		out.push_back(makeVolume(g_known[i], current[i]));
	return !out.empty();
}

bool fsVolumeByRefNum(FSVolumeRefNum vRefNum, FSVolume& out)
{
	if (vRefNum == kBootVolumeRefNum)
	{
		// the startup volume is always the root file system: no need to list the mounts
		struct statfs sf;
		if (::statfs("/", &sf) == 0)
		{
			out.vRefNum = kBootVolumeRefNum;
			out.mountPoint = "/";
			out.name = kBootVolumeName;
			out.readOnly = (sf.f_flags & MNT_RDONLY) != 0;
			out.info = sf;
			return true;
		}
	}
	std::vector<FSVolume> all;
	if (!fsVolumeList(all))
		return false;
	for (const FSVolume& v : all)
		if (v.vRefNum == vRefNum)
		{
			out = v;
			return true;
		}
	return false;
}

bool fsVolumeByName(const std::string& name, FSVolume& out)
{
	std::vector<FSVolume> all;
	if (!fsVolumeList(all))
		return false;
	// volume names are compared without regard to case, as the names of HFS are
	for (const FSVolume& v : all)
		if (v.name.size() == name.size() && strncasecmp(v.name.c_str(), name.c_str(), name.size()) == 0)
		{
			out = v;
			return true;
		}
	return false;
}

bool fsVolumeForPath(const std::string& path, FSVolume& out)
{
	struct statfs sf;
	if (path.empty() || ::statfs(path.c_str(), &sf) != 0)
		return fsVolumeByRefNum(kBootVolumeRefNum, out);

	{
		std::lock_guard<std::mutex> lock(g_volumesLock);
		for (const KnownVolume& k : g_known)
			if (k.mountPoint == sf.f_mntonname && sameFilesystem(k.fsid, sf.f_fsid))
			{
				out = makeVolume(k, sf);
				return true;
			}
	}

	{
		std::lock_guard<std::mutex> lock(g_volumesLock);
		for (const HiddenMount& h : g_hidden)
			if (h.mountPoint == sf.f_mntonname && sameFilesystem(h.fsid, sf.f_fsid))
				for (const KnownVolume& k : g_known)
					if (k.vRefNum == h.vRefNum)
					{
						out = makeVolume(k, sf);
						return true;
					}
	}

	// a mount the list has not seen yet; a path on a hidden mount (not a volume) belongs to the volume it is below
	std::vector<FSVolume> all;
	fsVolumeList(all);
	const FSVolume* best = nullptr;
	for (const FSVolume& v : all)
	{
		if (v.mountPoint == sf.f_mntonname && sameFilesystem(v.info.f_fsid, sf.f_fsid))
		{
			out = v;
			return true;
		}
		const size_t length = v.mountPoint.size();
		if (v.mountPoint == "/" || (path.compare(0, length, v.mountPoint) == 0 && (path.size() == length || path[length] == '/')))
			if (!best || best->mountPoint.size() < length)
				best = &v;
	}
	if (best)
	{
		out = *best;
		std::lock_guard<std::mutex> lock(g_volumesLock);
		HiddenMount hidden;
		hidden.mountPoint = sf.f_mntonname;
		hidden.fsid = sf.f_fsid;
		hidden.vRefNum = best->vRefNum;
		g_hidden.push_back(hidden);
		return true;
	}
	return false;
}

FSVolumeRefNum fsVolumeRefNumForPath(const std::string& path)
{
	FSVolume v;
	return fsVolumeForPath(path, v) ? v.vRefNum : kBootVolumeRefNum;
}

bool fsPathIsMountPoint(const std::string& path, const struct stat& st)
{
	if (path == "/")
		return true;
	size_t slash = path.find_last_of('/');
	std::string parent = (slash == std::string::npos || slash == 0) ? std::string("/") : path.substr(0, slash);
	struct stat pst;
	// the root of a file system is on another device than the directory it is mounted in
	return ::stat(parent.c_str(), &pst) == 0 && pst.st_dev != st.st_dev;
}

bool fsPathIsVolumeRoot(const std::string& path, const struct stat& st)
{
	if (!fsPathIsMountPoint(path, st))
		return false;
	// a mount point of a hidden file system (such as /proc) is no volume's root
	FSVolume vol;
	return fsVolumeForPath(path, vol) && vol.mountPoint == path;
}

// ---- Floppy drives ---------------------------------------------------------------------------
//
// A classic program finds the disk of an attached image that has a floppy's tracks as recorded in a floppy drive. The Disk Driver of the
// classic layer (Classic/classic_floppy.c) reads the tracks through the functions below, which it finds by name.

SInt16 fsClassicDriveNumber(FSVolumeRefNum vRefNum)
{
	if (vRefNum != kBootVolumeRefNum)
	{
		std::lock_guard<std::mutex> lock(g_volumesLock);
		for (int i = 0; i < kClassicFloppyDrives; i++)
			if (g_floppyDrives[i].vRefNum == vRefNum)
				return (SInt16) (i + 1);
	}
	return (SInt16) (kClassicFirstDrive + (kBootVolumeRefNum - vRefNum));
}

SInt16 fsClassicDriverRefNum(FSVolumeRefNum vRefNum)
{
	return fsClassicDriveNumber(vRefNum) < kClassicFirstDrive ? kClassicFloppyDriverRefNum : kClassicDiskDriverRefNum;
}

// The drive with the volume that is in it now, or null if there is no such drive. Called with the lock held.
static FloppyDrive* floppyDriveLocked(SInt16 number)
{
	if (number < 1 || number > kClassicFloppyDrives)
		return nullptr;
	FloppyDrive& drive = g_floppyDrives[number - 1];
	struct statfs sf;
	// the mounts are only listed again when the disk is not there or is another one
	if (!drive.vRefNum || ::statfs(drive.mountPoint.c_str(), &sf) != 0 || !sameFilesystem(sf.f_fsid, drive.fsid))
		refreshLocked(nullptr);
	return drive.exists ? &drive : nullptr;
}

bool fsClassicFloppyDrive(SInt16 number, FSVolumeRefNum* vRefNum, uint32_t* blocks)
{
	std::lock_guard<std::mutex> lock(g_volumesLock);
	const FloppyDrive* drive = floppyDriveLocked(number);
	if (!drive)
		return false;
	*vRefNum = drive->vRefNum;
	if (blocks)
		*blocks = !drive->vRefNum ? 0 : drive->disk[DARLING_FLOPPY_DISK_SIDES]
			* (drive->disk[DARLING_FLOPPY_DISK_ENCODING] == DARLING_FLOPPY_MFM ? 1440 : 800);
	return true;
}

SInt16 fsClassicVolumeOfDrive(SInt16 number)
{
	FSVolumeRefNum vRefNum;
	if (!g_fsClassicProgram || number <= 0)
		return number;
	if (number >= kClassicFirstDrive)
		return (SInt16) (kBootVolumeRefNum - (number - kClassicFirstDrive));
	return fsClassicFloppyDrive(number, &vRefNum, nullptr) && vRefNum ? vRefNum : number;
}

// The disk in a floppy drive: 1 with its description (darling-dmg/floppy_tracks.h) and a number that no other disk has had, 0 if the
// drive is empty, -1 if there is no such drive
extern "C" int _FSGetFloppyDisk(SInt16 number, uint8_t* disk, SInt16* identity)
{
	std::lock_guard<std::mutex> lock(g_volumesLock);
	const FloppyDrive* drive = floppyDriveLocked(number);
	if (!drive)
		return -1;
	if (!drive->vRefNum)
		return 0;
	memcpy(disk, drive->disk, sizeof(drive->disk));
	*identity = drive->vRefNum;
	return 1;
}

// One side of a cylinder of the disk in the drive, in the form of darling-dmg/floppy_tracks.h: its length, or -1 if it cannot be read
extern "C" SInt32 _FSReadFloppyTrack(SInt16 number, UInt32 cylinder, UInt32 side, void* buffer, UInt32 size)
{
	std::string mountPoint;
	{
		std::lock_guard<std::mutex> lock(g_volumesLock);
		const FloppyDrive* drive = floppyDriveLocked(number);
		if (!drive || !drive->vRefNum)
			return -1;
		mountPoint = drive->mountPoint;
	}
	char name[64];
	snprintf(name, sizeof(name), DARLING_FLOPPY_TRACK_XATTR_FORMAT, (unsigned) cylinder, (unsigned) side);
	return (SInt32) getxattr(mountPoint.c_str(), name, buffer, size, 0, 0);
}

// Takes the disk out of the drive as the Finder does: false if its volume is in use
extern "C" Boolean _FSEjectFloppy(SInt16 number)
{
	FSVolumeRefNum vRefNum;
	return fsClassicFloppyDrive(number, &vRefNum, nullptr) && vRefNum && FSEjectVolumeSync(vRefNum, 0, nullptr) == noErr;
}

// ---- Eject -----------------------------------------------------------------------------------

// A volume is unmounted and its disk ejected through DiskArbitration, which is the way NSWorkspace does it
// (-[NSWorkspace unmountAndEjectDeviceAtURL:error:]): the disk of the volume's mount point, as a whole disk, is unmounted and then ejected, and each
// request answers on a run loop of its own, which is waited for here. DiskArbitration is bound when it is first needed: the File
// Manager is below it in the 32-bit PowerPC slice, which has no DiskArbitration, and answers errFSOperationNotSupported there.
namespace
{
	typedef const struct __DASession* DASessionRef;
	typedef const struct __DADissenter* DADissenterRef;
	typedef void (*DADiskCallback)(DADiskRef disk, DADissenterRef dissenter, void* context);

	struct DiskArbitration
	{
		DASessionRef (*sessionCreate)(CFAllocatorRef);
		DADiskRef (*diskFromVolumePath)(CFAllocatorRef, DASessionRef, CFURLRef);
		DADiskRef (*copyWholeDisk)(DADiskRef);
		void (*schedule)(DASessionRef, CFRunLoopRef, CFStringRef);
		void (*unschedule)(DASessionRef, CFRunLoopRef, CFStringRef);
		void (*unmount)(DADiskRef, uint32_t, DADiskCallback, void*);
		void (*eject)(DADiskRef, uint32_t, DADiskCallback, void*);
		void (*mount)(DADiskRef, CFURLRef, uint32_t, DADiskCallback, void*);
		DADiskRef (*diskFromBSDName)(CFAllocatorRef, DASessionRef, const char*);
		const char* (*getBSDName)(DADiskRef);
		CFTypeID (*getDiskTypeID)(void);
		CFDictionaryRef (*copyDescription)(DADiskRef);
		const CFStringRef* volumePathKey;
	};

	const uint32_t kUnmountOptionWhole = 0x00000001;
	const uint32_t kUnmountOptionForce = 0x00080000;
	const uint32_t kEjectOptionDefault = 0;

	bool loadDiskArbitration(DiskArbitration* da)
	{
		static void* const handle = dlopen("/System/Library/Frameworks/DiskArbitration.framework/DiskArbitration", RTLD_LAZY);
		if (!handle)
			return false;
		da->sessionCreate = (DASessionRef (*)(CFAllocatorRef)) dlsym(handle, "DASessionCreate");
		da->diskFromVolumePath = (DADiskRef (*)(CFAllocatorRef, DASessionRef, CFURLRef)) dlsym(handle, "DADiskCreateFromVolumePath");
		da->copyWholeDisk = (DADiskRef (*)(DADiskRef)) dlsym(handle, "DADiskCopyWholeDisk");
		da->schedule = (void (*)(DASessionRef, CFRunLoopRef, CFStringRef)) dlsym(handle, "DASessionScheduleWithRunLoop");
		da->unschedule = (void (*)(DASessionRef, CFRunLoopRef, CFStringRef)) dlsym(handle, "DASessionUnscheduleFromRunLoop");
		da->unmount = (void (*)(DADiskRef, uint32_t, DADiskCallback, void*)) dlsym(handle, "DADiskUnmount");
		da->eject = (void (*)(DADiskRef, uint32_t, DADiskCallback, void*)) dlsym(handle, "DADiskEject");
		da->mount = (void (*)(DADiskRef, CFURLRef, uint32_t, DADiskCallback, void*)) dlsym(handle, "DADiskMount");
		da->diskFromBSDName = (DADiskRef (*)(CFAllocatorRef, DASessionRef, const char*)) dlsym(handle, "DADiskCreateFromBSDName");
		da->getBSDName = (const char* (*)(DADiskRef)) dlsym(handle, "DADiskGetBSDName");
		da->getDiskTypeID = (CFTypeID (*)(void)) dlsym(handle, "DADiskGetTypeID");
		da->copyDescription = (CFDictionaryRef (*)(DADiskRef)) dlsym(handle, "DADiskCopyDescription");
		da->volumePathKey = (const CFStringRef*) dlsym(handle, "kDADiskDescriptionVolumePathKey");
		return da->sessionCreate && da->diskFromVolumePath && da->copyWholeDisk && da->schedule && da->unschedule && da->unmount && da->eject;
	}

	struct EjectRequest
	{
		bool done;
		bool dissented;
	};

	void ejectRequestCompleted(DADiskRef, DADissenterRef dissenter, void* context)
	{
		EjectRequest* request = (EjectRequest*) context;
		request->dissented = dissenter != nullptr;
		request->done = true;
	}

	// A request always completes, but the wait is bounded so that a daemon that has gone away cannot hang the caller
	bool ejectRequestWait(EjectRequest* request, CFStringRef mode)
	{
		const CFAbsoluteTime limit = CFAbsoluteTimeGetCurrent() + 60;
		while (!request->done && CFAbsoluteTimeGetCurrent() < limit)
			CFRunLoopRunInMode(mode, 0.25, true);
		return request->done && !request->dissented;
	}
}

// Ejecting unmounts the whole disk first; unmounting alone takes only the volume.
static OSStatus detachVolumeMount(const std::string& mountPoint, bool eject, uint32_t unmountOptions)
{
	DiskArbitration da;
	if (!loadDiskArbitration(&da))
		return errFSOperationNotSupported;

	OSStatus result = fBsyErr;
	CFStringRef mode = CFSTR("FSEjectVolumeRunLoopMode");
	CFRunLoopRef runLoop = CFRunLoopGetCurrent();
	CFURLRef url = CFURLCreateFromFileSystemRepresentation(nullptr, (const UInt8*) mountPoint.c_str(), mountPoint.size(), true);
	DASessionRef session = da.sessionCreate(nullptr);
	DADiskRef disk = (session && url) ? da.diskFromVolumePath(nullptr, session, url) : nullptr;
	DADiskRef whole = (disk && eject) ? da.copyWholeDisk(disk) : nullptr;
	DADiskRef target = eject ? whole : disk;
	if (target)
	{
		EjectRequest unmount = { false, false }, ejection = { false, false };
		da.schedule(session, runLoop, mode);
		da.unmount(target, unmountOptions, ejectRequestCompleted, &unmount);
		if (ejectRequestWait(&unmount, mode))
		{
			if (!eject)
				result = noErr;
			else
			{
				da.eject(whole, kEjectOptionDefault, ejectRequestCompleted, &ejection);
				if (ejectRequestWait(&ejection, mode))
					result = noErr;
			}
		}
		da.unschedule(session, runLoop, mode);
	}
	if (whole)
		CFRelease(whole);
	if (disk)
		CFRelease(disk);
	if (session)
		CFRelease(session);
	if (url)
		CFRelease(url);
	return result;
}

OSStatus fsEjectVolumeMount(const std::string& mountPoint)
{
	return detachVolumeMount(mountPoint, true, kUnmountOptionWhole);
}

OSStatus fsUnmountVolumeMount(const std::string& mountPoint, bool force)
{
	return detachVolumeMount(mountPoint, false, force ? kUnmountOptionForce : 0);
}

OSStatus FSCopyURLForVolume(FSVolumeRefNum vRefNum, CFURLRef* url)
{
	if (!url)
		return paramErr;
	*url = nullptr;

	FSVolume volume;
	if (!fsVolumeByRefNum(vRefNum, volume))
		return nsvErr;

	*url = CFURLCreateFromFileSystemRepresentation(nullptr, (const UInt8*) volume.mountPoint.data(),
		volume.mountPoint.size(), true);
	if (!*url)
		return memFullErr;
	return noErr;
}

OSStatus FSCopyDADiskForVolume(FSVolumeRefNum vRefNum, DADiskRef* disk)
{
	if (!disk)
		return paramErr;
	*disk = nullptr;

	CFURLRef url;
	OSStatus result = FSCopyURLForVolume(vRefNum, &url);
	if (result != noErr)
		return result;

	DiskArbitration da;
	if (!loadDiskArbitration(&da))
		result = errFSOperationNotSupported;
	else
	{
		DASessionRef session = da.sessionCreate(nullptr);
		if (session)
		{
			*disk = da.diskFromVolumePath(nullptr, session, url);
			CFRelease(session);
		}
		result = *disk ? (OSStatus) noErr : (OSStatus) nsvErr;
	}
	CFRelease(url);
	return result;
}

static OSStatus volumeForDADisk(const DiskArbitration& da, DADiskRef disk, FSVolumeRefNum* vRefNum)
{
	if (!da.getDiskTypeID || !da.copyDescription || !da.volumePathKey)
		return errFSOperationNotSupported;
	if (CFGetTypeID(disk) != da.getDiskTypeID())
		return paramErr;
	CFDictionaryRef info = da.copyDescription(disk);
	if (!info)
		return nsvErr;

	CFURLRef url = (CFURLRef) CFDictionaryGetValue(info, *da.volumePathKey);
	char path[PATH_MAX];
	FSVolume volume;
	bool found = url && CFURLGetFileSystemRepresentation(url, true, (UInt8*) path, sizeof(path))
		&& fsVolumeForPath(path, volume) && volume.mountPoint == path;
	CFRelease(info);
	if (!found)
		return nsvErr;

	*vRefNum = volume.vRefNum;
	return noErr;
}

OSStatus FSGetVolumeForDADisk(DADiskRef disk, FSVolumeRefNum* vRefNum)
{
	if (!disk || !vRefNum)
		return paramErr;
	DiskArbitration da;
	if (!loadDiskArbitration(&da))
		return errFSOperationNotSupported;
	return volumeForDADisk(da, disk, vRefNum);
}

OSStatus FSCopyDiskIDForVolume(FSVolumeRefNum vRefNum, CFStringRef* diskID)
{
	if (!diskID)
		return paramErr;
	*diskID = nullptr;
	DiskArbitration da;
	if (!loadDiskArbitration(&da) || !da.getBSDName)
		return errFSOperationNotSupported;

	DADiskRef disk;
	OSStatus result = FSCopyDADiskForVolume(vRefNum, &disk);
	if (result != noErr)
		return result;
	const char* name = da.getBSDName(disk);
	if (name)
		*diskID = CFStringCreateWithCString(nullptr, name, kCFStringEncodingUTF8);
	else
		result = nsvErr;
	CFRelease(disk);
	if (result != noErr)
		return result;
	if (!*diskID)
		return memFullErr;
	return noErr;
}

OSStatus FSGetVolumeForDiskID(CFStringRef diskID, FSVolumeRefNum* vRefNum)
{
	if (!diskID || !vRefNum || CFGetTypeID(diskID) != CFStringGetTypeID())
		return paramErr;
	char name[PATH_MAX];
	if (!CFStringGetCString(diskID, name, sizeof(name), kCFStringEncodingUTF8) || !*name)
		return paramErr;

	DiskArbitration da;
	if (!loadDiskArbitration(&da) || !da.diskFromBSDName)
		return errFSOperationNotSupported;
	DASessionRef session = da.sessionCreate(nullptr);
	if (!session)
		return nsvErr;
	DADiskRef disk = da.diskFromBSDName(nullptr, session, name);
	CFRelease(session);
	if (!disk)
		return nsvErr;

	OSStatus result = volumeForDADisk(da, disk, vRefNum);
	CFRelease(disk);
	return result;
}

OSStatus FSMountLocalVolumeSync(CFStringRef diskID, CFURLRef mountDir, FSVolumeRefNum* mountedVolumeRefNum, OptionBits flags)
{
	if (!diskID || !mountedVolumeRefNum || CFGetTypeID(diskID) != CFStringGetTypeID()
		|| (mountDir && CFGetTypeID(mountDir) != CFURLGetTypeID()))
		return paramErr;
	*mountedVolumeRefNum = kFSInvalidVolumeRefNum;
	if (flags)
		return paramErr;
	char name[PATH_MAX];
	if (!CFStringGetCString(diskID, name, sizeof(name), kCFStringEncodingUTF8) || !*name)
		return paramErr;
	DiskArbitration da;
	if (!loadDiskArbitration(&da) || !da.diskFromBSDName || !da.mount)
		return errFSOperationNotSupported;
	DASessionRef session = da.sessionCreate(nullptr);
	if (!session)
		return nsvErr;
	DADiskRef disk = da.diskFromBSDName(nullptr, session, name);
	OSStatus result = nsvErr;
	if (disk)
	{
		CFRunLoopRef loop = CFRunLoopGetCurrent();
		CFStringRef mode = CFSTR("FSMountVolumeRunLoopMode");
		EjectRequest request = {};
		da.schedule(session, loop, mode);
		da.mount(disk, mountDir, 0, ejectRequestCompleted, &request);
		result = ejectRequestWait(&request, mode) ? volumeForDADisk(da, disk, mountedVolumeRefNum) : (OSStatus) fBsyErr;
		da.unschedule(session, loop, mode);
		CFRelease(disk);
	}
	CFRelease(session);
	return result;
}

OSStatus FSMountServerVolumeSync(CFURLRef url, CFURLRef mountDir, CFStringRef user, CFStringRef password,
	FSVolumeRefNum* mountedVolumeRefNum, OptionBits flags)
{
	if (!url || !mountedVolumeRefNum || CFGetTypeID(url) != CFURLGetTypeID())
		return paramErr;
	*mountedVolumeRefNum = kFSInvalidVolumeRefNum;
	// Darling has no network volume mount service.
	(void) mountDir;
	(void) user;
	(void) password;
	(void) flags;
	return errFSOperationNotSupported;
}
