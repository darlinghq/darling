// The folders of /Library that a freshly installed macOS has and installers write into without creating them.
// The list and the modes are those of macOS 10.14.4.
#include <stdio.h>
#include <sys/stat.h>

static const struct {
	const char* name;
	mode_t mode;
} folders[] = {
	{"Application Support", 0755}, {"Audio", 0755}, {"Bundles", 0755}, {"Caches", 01777},
	{"ColorPickers", 0755}, {"ColorSync", 0755}, {"Components", 0755}, {"Compositions", 0755},
	{"Contextual Menu Items", 0755}, {"CoreMediaIO", 0755}, {"Desktop Pictures", 0755},
	{"DirectoryServices", 0755}, {"Documentation", 0755}, {"Extensions", 0755}, {"Filesystems", 0755},
	{"Fonts", 01775}, {"Frameworks", 0755}, {"Graphics", 0755}, {"Image Capture", 0755},
	{"Input Methods", 0755}, {"Internet Plug-Ins", 0755}, {"Java", 0755}, {"Keyboard Layouts", 0755},
	{"Keychains", 0755}, {"LaunchAgents", 0755}, {"LaunchDaemons", 0755}, {"Logs", 0755},
	{"Modem Scripts", 0755}, {"PDF Services", 0755}, {"PreferencePanes", 0755}, {"Preferences", 0755},
	{"Printers", 0755}, {"QuickLook", 0755}, {"QuickTime", 0755}, {"Receipts", 0775},
	{"Screen Savers", 0755}, {"ScriptingAdditions", 0755}, {"Scripts", 0755}, {"Security", 0755},
	{"Speech", 0755}, {"Spotlight", 0755}, {"StartupItems", 0755}, {"User Pictures", 0755},
	{"Video", 0755}, {"WebServer", 0755}, {"Widgets", 0755},
};

int main(void) {
	int failures = 0;
	for (size_t i = 0; i < sizeof(folders) / sizeof(folders[0]); i++) {
		char path[128];
		struct stat status;
		snprintf(path, sizeof(path), "/Library/%s", folders[i].name);
		if (stat(path, &status) != 0 || !S_ISDIR(status.st_mode)) {
			printf("FAIL: %s is not a folder\n", path);
			failures++;
		} else if ((status.st_mode & 07777) != folders[i].mode) {
			printf("FAIL: %s has mode %o, not %o\n", path, status.st_mode & 07777, folders[i].mode);
			failures++;
		}
	}
	if (failures == 0)
		puts("PASS");
	return failures != 0;
}
