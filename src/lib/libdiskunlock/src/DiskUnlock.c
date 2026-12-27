/*
	libDiskUnlock

	Unlocks a volume, which is a privileged operation the installer and setup paths
	hand off to. Boot Camp Assistant names this library in a load command and
	calls into it.

	DUUnlockVolume is declared with an untyped object parameter rather than an
	NSString, because the caller passes a bridged NSString but this is a C
	translation unit with no Foundation headers available to name the type. The
	parameter is a single object pointer either way, so the ABI is unaffected.

	There is no disk to unlock here, and unlocking is a privileged operation that
	needs a real volume to act on, so this does nothing. The caller discards the
	result, which is consistent with a request whose outcome it does not report.
*/

#include <stdio.h>

typedef int libdiskunlock_translation_unit_not_empty;

void DUUnlockVolume(void* volumeName)
{
	(void)volumeName;
}

/*
	Disk Utility links this one. Its arguments and result are not known. It
	unlocks nothing, and a caller may read the 0 as success, so it says so.
*/
void* DUUnlockVolumeWithOptions(void)
{
	fputs("Stub called: DUUnlockVolumeWithOptions, no volume was unlocked\n", stderr);
	return 0;
}
