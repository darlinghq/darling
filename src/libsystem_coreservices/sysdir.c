#include <NSSystemDirectories.h>
#include <limits.h>
#include <pwd.h>
#include <string.h>
#include <sysdir.h>
#include <unistd.h>

// Domain of the private function: the user's directories again, after all others, with the path of the home directory in
// place of the tilde. The public functions leave out this bit. Observed on macOS 26.7.3.
#define FULL_USER_DOMAIN 0x10
// Set in the state while those are listed
#define LISTING_FULL_USER 0x20
#define DIRECTORY_BITS 0xff000000
// Only NSSystemDirectories.c knows this one. macOS lists nothing for it.
#define HOME_DIRECTORY 103

sysdir_search_path_enumeration_state sysdir_start_search_path_enumeration(sysdir_search_path_directory_t dir,
		sysdir_search_path_domain_mask_t domainMask)
{
	return NSStartSearchPathEnumeration((NSSearchPathDirectory) dir, (NSSearchPathDomainMask) domainMask);
}

// Find My imports this. Test: tests/src/small_private_functions.m
sysdir_search_path_enumeration_state sysdir_start_search_path_enumeration_private(sysdir_search_path_directory_t dir,
		sysdir_search_path_domain_mask_t domainMask)
{
	sysdir_search_path_enumeration_state state = sysdir_start_search_path_enumeration(dir, domainMask);
	if (!state || dir == HOME_DIRECTORY)
		return state;
	return state | (domainMask & FULL_USER_DOMAIN);
}

static int expandTilde(char *path)
{
	char buffer[4096], full[PATH_MAX];
	struct passwd entry, *user = NULL;
	if (getpwuid_r(getuid(), &entry, buffer, sizeof(buffer), &user) != 0 || !user)
		return 0;
	if (strlcpy(full, user->pw_dir, sizeof(full)) >= sizeof(full) || strlcat(full, path + 1, sizeof(full)) >= sizeof(full))
		return 0;
	strlcpy(path, full, PATH_MAX);
	return 1;
}

sysdir_search_path_enumeration_state sysdir_get_next_search_path_enumeration(sysdir_search_path_enumeration_state state, 
		char *path)
{
	unsigned int extra = state & (FULL_USER_DOMAIN | LISTING_FULL_USER);
	unsigned int next = NSGetNextSearchPathEnumeration((NSSearchPathEnumerationState) (state & ~extra), path);
	if (!next && (extra & FULL_USER_DOMAIN)) {
		extra = LISTING_FULL_USER;
		next = NSGetNextSearchPathEnumeration((NSSearchPathEnumerationState) ((state & DIRECTORY_BITS) | NSUserDomainMask), path);
	}
	if (!next || (extra == LISTING_FULL_USER && !expandTilde(path)))
		return 0;
	return (sysdir_search_path_enumeration_state) (next | extra);
}
