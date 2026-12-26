/*
This file is part of Darling.

Copyright (C) 2026 Darling Developers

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

#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "launcher-status.h"

const char* launcherStatusModeName(enum launcher_mode mode)
{
	switch (mode)
	{
		case LAUNCHER_MODE_ROOT:
			return "root";
		case LAUNCHER_MODE_ROOTLESS:
			return "rootless";
		case LAUNCHER_MODE_NONROOT:
			return "nonroot";
		default:
			return "none";
	}
}

static void writeString(FILE* out, const char* value)
{
	if (value == NULL)
	{
		fputs("null", out);
		return;
	}

	fputc('"', out);
	for (const unsigned char* p = (const unsigned char*) value; *p != '\0'; ++p)
	{
		switch (*p)
		{
			case '"':
				fputs("\\\"", out);
				break;
			case '\\':
				fputs("\\\\", out);
				break;
			case '\b':
				fputs("\\b", out);
				break;
			case '\f':
				fputs("\\f", out);
				break;
			case '\n':
				fputs("\\n", out);
				break;
			case '\r':
				fputs("\\r", out);
				break;
			case '\t':
				fputs("\\t", out);
				break;
			default:
				if (*p < 0x20)
					fprintf(out, "\\u%04x", (unsigned) *p);
				else
					fputc(*p, out);
				break;
		}
	}
	fputc('"', out);
}

static void writeBoolField(FILE* out, const char* indent, const char* name, bool value)
{
	fprintf(out, "%s\"%s\": %s", indent, name, value ? "true" : "false");
}

static void writeStringField(FILE* out, const char* indent, const char* name, const char* value)
{
	fprintf(out, "%s\"%s\": ", indent, name);
	writeString(out, value);
}

static void writeNumberField(FILE* out, const char* indent, const char* name, long value)
{
	fprintf(out, "%s\"%s\": %ld", indent, name, value);
}

static void writeArrayField(FILE* out, const char* indent, const char* name, const char* const* items, size_t count)
{
	fprintf(out, "%s\"%s\": [", indent, name);

	for (size_t i = 0; i < count; ++i)
	{
		if (i != 0)
			fputs(", ", out);
		writeString(out, items[i]);
	}

	fputc(']', out);
}

bool launcherStatusWriteJson(FILE* out, const struct launcher_status_facts* facts)
{
	if (out == NULL || facts == NULL)
		return false;

	fprintf(out, "{\n");
	fprintf(out, "  \"schema\": %d,\n", LAUNCHER_STATUS_SCHEMA);

	fputs("  \"darling\": {\n", out);
	writeStringField(out, "    ", "branch", facts->branch);
	fputs(",\n", out);
	writeStringField(out, "    ", "commit", facts->commit);
	fputs(",\n", out);
	writeStringField(out, "    ", "install_prefix", facts->installPrefix);
	fputs(",\n", out);
	writeStringField(out, "    ", "libexec", facts->libexecPath);
	fputs(",\n", out);
	writeBoolField(out, "    ", "setuid", facts->setuidInstall);
	fputs("\n  },\n", out);

	fputs("  \"mode\": {\n", out);
	writeStringField(out, "    ", "selected", launcherStatusModeName(facts->mode));
	fputs(",\n", out);
	writeStringField(out, "    ", "reason", facts->modeReason);
	fputs(",\n", out);
	writeStringField(out, "    ", "privilege", facts->privilege);
	fputs("\n  },\n", out);

	fputs("  \"host\": {\n", out);
	writeBoolField(out, "    ", "userns_allowed", facts->usernsAllowed);
	fputs(",\n", out);
	writeBoolField(out, "    ", "apparmor_restricts_userns", facts->apparmorRestrictsUserns);
	fputs(",\n", out);
	writeBoolField(out, "    ", "binfmt_macho_registered", facts->binfmtMachoRegistered);
	fputs(",\n", out);
	writeBoolField(out, "    ", "muvm", facts->muvmAvailable);
	fputs(",\n", out);
	writeBoolField(out, "    ", "fuse_overlayfs", facts->fuseOverlayfsAvailable);
	fputs(",\n", out);
	writeBoolField(out, "    ", "bwrap_available", facts->bwrapAvailable);
	fputs(",\n", out);
	writeStringField(out, "    ", "bwrap_path", facts->bwrapPath);
	fputs("\n  },\n", out);

	fputs("  \"sandbox\": {\n", out);
	writeStringField(out, "    ", "type", facts->sandboxType);
	fputs(",\n", out);
	writeStringField(out, "    ", "app_id", facts->sandboxAppId);
	fputs(",\n", out);
	writeStringField(out, "    ", "instance_id", facts->sandboxInstanceId);
	fputs(",\n", out);
	writeStringField(out, "    ", "version", facts->sandboxVersion);
	fputs(",\n", out);
	writeBoolField(out, "    ", "runtime", facts->sandboxRuntimeRef);
	fputs(",\n", out);
	writeBoolField(out, "    ", "multiarch", facts->sandboxMultiarch);
	fputs("\n  },\n", out);

	fputs("  \"session\": {\n", out);
	writeStringField(out, "    ", "xdg_runtime_dir", facts->xdgRuntimeDir);
	fputs(",\n", out);
	fputs("    \"display\": {\n", out);
	writeBoolField(out, "      ", "x11", facts->displayX11);
	fputs(",\n", out);
	writeBoolField(out, "      ", "wayland", facts->displayWayland);
	fputs(",\n", out);
	writeStringField(out, "      ", "backend", facts->displayBackend);
	fputs(",\n", out);
	writeStringField(out, "      ", "source", facts->displaySource);
	fputs("\n    },\n", out);
	fputs("    \"pulse\": {\n", out);
	writeStringField(out, "      ", "server", facts->pulseServer);
	fputs(",\n", out);
	writeStringField(out, "      ", "runtime_path", facts->pulseRuntimePath);
	fputs(",\n", out);
	writeStringField(out, "      ", "cookie", facts->pulseCookie);
	fputs(",\n", out);
	writeBoolField(out, "      ", "cookie_exists", facts->pulseCookieExists);
	fputs("\n    },\n", out);
	fputs("    \"pipewire\": {\n", out);
	writeStringField(out, "      ", "remote", facts->pipewireRemote);
	fputs(",\n", out);
	writeStringField(out, "      ", "socket", facts->pipewireSocket);
	fputs(",\n", out);
	writeBoolField(out, "      ", "socket_exists", facts->pipewireSocketExists);
	fputs("\n    },\n", out);
	fputs("    \"dbus\": {\n", out);
	writeStringField(out, "      ", "address", facts->dbusAddress);
	fputs(",\n", out);
	writeStringField(out, "      ", "socket", facts->dbusSocket);
	fputs(",\n", out);
	writeBoolField(out, "      ", "socket_exists", facts->dbusSocketExists);
	fputs("\n    }\n  },\n", out);

	fputs("  \"prefix\": {\n", out);
	writeStringField(out, "    ", "path", facts->prefix);
	fputs(",\n", out);
	writeStringField(out, "    ", "error", facts->prefixError);
	fputs(",\n", out);
	writeStringField(out, "    ", "state", facts->prefixState);
	fputs(",\n", out);
	writeBoolField(out, "    ", "owned_by_user", facts->prefixOwnedByUser);
	fputs(",\n", out);
	writeBoolField(out, "    ", "writable", facts->prefixWritable);
	fputs(",\n", out);
	fputs("    \"marker\": {\n", out);
	writeBoolField(out, "      ", "present", facts->marker.present);
	fputs(",\n", out);
	writeBoolField(out, "      ", "readable", !facts->marker.unreadable);
	fputs(",\n", out);
	writeNumberField(out, "      ", "schema", facts->marker.schema);
	fputs(",\n", out);
	writeStringField(out, "      ", "created_by", facts->marker.createdBy[0] != '\0' ? facts->marker.createdBy : NULL);
	fputs(",\n", out);
	writeNumberField(out, "      ", "created", facts->marker.created);
	fputs("\n    },\n", out);
	fputs("    \"fs_mode\": {\n", out);
	writeStringField(out, "      ", "selected", facts->fsMode);
	fputs(",\n", out);
	writeStringField(out, "      ", "source", facts->fsModeSource);
	fputs(",\n", out);
	writeStringField(out, "      ", "recorded", facts->recordedFsMode);
	fputs("\n    }\n  },\n", out);

	fputs("  \"image\": {\n", out);
	writeStringField(out, "    ", "path", facts->imagePath);
	fputs(",\n", out);
	writeBoolField(out, "    ", "exists", facts->imageExists);
	fputs(",\n", out);
	writeBoolField(out, "    ", "owned_by_user", facts->imageOwnedByUser);
	fputs(",\n", out);
	writeBoolField(out, "    ", "writable", facts->imageWritable);
	fputs(",\n", out);
	writeArrayField(out, "    ", "slices", facts->slices, facts->sliceCount);
	fputs(",\n", out);
	writeArrayField(out, "    ", "emulators", facts->emulators, facts->emulatorCount);
	fputs("\n  },\n", out);

	fputs("  \"container\": {\n", out);
	writeBoolField(out, "    ", "running", facts->containerRunning);
	fputs(",\n", out);
	if (facts->containerRunning && facts->containerPid > 0)
		writeNumberField(out, "    ", "pid", facts->containerPid);
	else
		fprintf(out, "    \"pid\": null");
	fputs(",\n", out);
	writeStringField(out, "    ", "mode", facts->containerMode);
	fputs(",\n", out);
	writeStringField(out, "    ", "user", facts->guestUser);
	fputs(",\n", out);
	writeStringField(out, "    ", "shellspawn_socket", facts->shellspawnSocket);
	fputs(",\n", out);
	writeBoolField(out, "    ", "shellspawn_socket_exists", facts->shellspawnSocketExists);
	fputs("\n  },\n", out);

	writeArrayField(out, "  ", "warnings", facts->warnings, facts->warningCount);
	fputs("\n}\n", out);

	return ferror(out) == 0;
}

char* launcherStatusEscape(const char* text, char* buffer, size_t size)
{
	size_t used = 0;

	if (buffer == NULL || size == 0)
		return buffer;

	if (text == NULL)
		text = "";

	for (const char* p = text; *p != '\0' && used + 1 < size; ++p)
	{
		unsigned char c = (unsigned char) *p;

		if ((c == '"' || c == '\\') && used + 2 < size)
		{
			buffer[used++] = '\\';
			buffer[used++] = (char) c;
		}
		else if (c < 0x20)
		{
			// A control character has no place in a single-line value; a space keeps it printable.
			buffer[used++] = ' ';
		}
		else
		{
			buffer[used++] = (char) c;
		}
	}

	buffer[used] = '\0';
	return buffer;
}

bool launcherStatusReadLine(const char* path, char* out, size_t size)
{
	char buffer[512];
	FILE* file;
	size_t length;

	if (path == NULL || out == NULL || size == 0)
		return false;

	out[0] = '\0';

	file = fopen(path, "r");
	if (file == NULL)
		return false;

	if (fgets(buffer, sizeof(buffer), file) == NULL)
	{
		fclose(file);
		return false;
	}
	fclose(file);

	length = strcspn(buffer, "\r\n");
	if (length >= size)
		length = size - 1;
	memcpy(out, buffer, length);
	out[length] = '\0';

	// An empty first line means the file records nothing; the caller should not have to check for an
	// empty string after being told the read succeeded.
	return length != 0;
}

long launcherStatusReadPid(const char* path)
{
	char line[64];
	char* end = NULL;
	long value;

	if (!launcherStatusReadLine(path, line, sizeof(line)))
		return -1;

	errno = 0;
	value = strtol(line, &end, 10);
	if (errno != 0 || end == line)
		return -1;
	while (end != NULL && isspace((unsigned char) *end))
		++end;
	if (end != NULL && *end != '\0')
		return -1;
	if (value <= 0)
		return -1;
	return value;
}

bool launcherStatusFindBubblewrap(const char* pathList, char* out, size_t size)
{
	// The rule darlingserver applies before it enters the sandbox (BwrapSandbox::findBubblewrap() in
	// bwrap-sandbox.cpp): only a root-owned regular file that group and others cannot write is a
	// bubblewrap this launcher may run. The two have to agree, so they are written the same way.
	const char* start = pathList;

	if (pathList == NULL || out == NULL || size == 0)
		return false;

	while (*start != '\0')
	{
		const char* end = strchr(start, ':');
		size_t length = (end == NULL) ? strlen(start) : (size_t) (end - start);
		char directory[PATH_MAX];
		char candidate[PATH_MAX];
		struct stat st;

		// An empty component names the working directory and a relative one is the user's, so neither
		// is a place to look for a program the container would run.
		if (length > 0 && length < sizeof(directory) && start[0] == '/')
		{
			memcpy(directory, start, length);
			directory[length] = '\0';

			if (snprintf(candidate, sizeof(candidate), "%s/bwrap", directory) < (int) sizeof(candidate)
				&& lstat(candidate, &st) == 0
				&& S_ISREG(st.st_mode)
				&& st.st_uid == 0
				&& (st.st_mode & (S_IWGRP | S_IWOTH)) == 0
				&& access(candidate, X_OK) == 0
				&& snprintf(out, size, "%s", candidate) < (int) size)
			{
				return true;
			}
		}

		if (end == NULL)
			break;
		start = end + 1;
	}

	out[0] = '\0';
	return false;
}

bool launcherStatusPathIsSocket(const char* path)
{
	struct stat st;

	return path != NULL && path[0] != '\0' && stat(path, &st) == 0 && S_ISSOCK(st.st_mode);
}

void launcherStatusDisplayBackend(const char* requested, const char* x11, const char* wayland,
	const char** backend, const char** source)
{
	// WaylandBackendSelected() in cocotron, without its DisplayBackend preference step: the environment
	// first, then (the guest's own preference, which this cannot read), then a compositor that
	// advertises itself through WAYLAND_DISPLAY.
	*backend = NULL;
	*source = NULL;

	if (requested != NULL && requested[0] != '\0')
	{
		if (strcasecmp(requested, "wayland") == 0)
		{
			*backend = "wayland";
			*source = "DARLING_APPKIT_BACKEND";
			return;
		}

		if (strcasecmp(requested, "x11") == 0)
		{
			*backend = "x11";
			*source = "DARLING_APPKIT_BACKEND";
			return;
		}

		// An unrecognised value is a configuration error the guest reports and ignores, so what is
		// left of the rule decides.
	}

	if (wayland != NULL && wayland[0] != '\0')
	{
		*backend = "wayland";
		*source = "WAYLAND_DISPLAY";
	}
	else if (x11 != NULL && x11[0] != '\0')
	{
		*backend = "x11";
		*source = "DISPLAY";
	}
}

bool launcherStatusDbusSocket(const char* address, char* out, size_t size)
{
	// A DBus address is `unix:` followed by comma-separated keys. Only `path=` names a file; an
	// abstract socket lives in the kernel's namespace and a tcp address has no socket to look at.
	const char* keys;

	if (address == NULL || out == NULL || size == 0 || strncmp(address, "unix:", 5) != 0)
		return false;

	keys = address + 5;

	while (*keys != '\0')
	{
		const char* end = strchr(keys, ',');
		size_t length = (end == NULL) ? strlen(keys) : (size_t) (end - keys);

		if (length > 5 && strncmp(keys, "path=", 5) == 0)
		{
			if (length - 5 >= size)
				return false;
			memcpy(out, keys + 5, length - 5);
			out[length - 5] = '\0';
			return true;
		}

		if (end == NULL)
			break;
		keys = end + 1;
	}

	return false;
}

bool launcherStatusInPath(const char* name, const char* pathEnv)
{
	const char* component;
	char candidate[4096];

	if (name == NULL || pathEnv == NULL)
		return false;

	component = pathEnv;
	while (component != NULL && *component != '\0')
	{
		const char* end = strchr(component, ':');
		size_t length = end == NULL ? strlen(component) : (size_t) (end - component);
		const char* directory = component;

		// An empty component means the working directory; "." names it too and is safer to use.
		if (length == 0)
		{
			directory = ".";
			length = 1;
		}

		if (length + strlen(name) + 2 < sizeof(candidate))
		{
			memcpy(candidate, directory, length);
			candidate[length] = '/';
			snprintf(candidate + length + 1, sizeof(candidate) - length - 1, "%s", name);
			if (access(candidate, X_OK) == 0)
				return true;
		}

		component = end == NULL ? NULL : end + 1;
	}

	return false;
}

bool launcherStatusBinftmMachoRegistered(const char* directory)
{
	// The registered handlers' files hold the magic as hex ("cf fa ed fe") and name the interpreter.
	static const char* const magics[] = {
		"cf fa ed fe",
		"ce fa ed fe",
		"ca fe ba be",
		"be ba fe ca",
	};
	DIR* dir;
	struct dirent* entry;

	if (directory == NULL)
		return false;

	dir = opendir(directory);
	if (dir == NULL)
		return false;

	while ((entry = readdir(dir)) != NULL)
	{
		char path[4096];
		char content[1024];
		ssize_t got;
		int fd;

		if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0 ||
			strcmp(entry->d_name, "status") == 0 || strcmp(entry->d_name, "register") == 0)
			continue;

		if (snprintf(path, sizeof(path), "%s/%s", directory, entry->d_name) >= (int) sizeof(path))
			continue;

		fd = open(path, O_RDONLY | O_CLOEXEC);
		if (fd < 0)
			continue;
		got = read(fd, content, sizeof(content) - 1);
		close(fd);
		if (got <= 0)
			continue;
		content[got] = '\0';

		for (size_t i = 0; i < sizeof(magics) / sizeof(*magics); ++i)
		{
			if (strstr(content, magics[i]) != NULL)
			{
				closedir(dir);
				return true;
			}
		}
	}

	closedir(dir);
	return false;
}

bool launcherStatusReadBool(const char* path, bool missing)
{
	char line[32];
	long value;
	char* end = NULL;

	if (path == NULL || !launcherStatusReadLine(path, line, sizeof(line)))
		return missing;

	errno = 0;
	value = strtol(line, &end, 10);
	if (errno != 0 || end == line)
		return missing;
	return value != 0;
}

// A Mach-O architecture, spelled as the image spells it (see the fat headers of the installed
// libraries). Unknown architectures are left out rather than reported as a number.
// Copies `value` into the fixed field `field` (a NUL-terminated string), cutting it off when it
// does not fit: these hold flatpak's own identifiers, whose length the file does not bound.
static void flatpakInfoField(char* field, size_t size, const char* value)
{
	size_t length = strlen(value);

	if (length >= size)
		length = size - 1;
	memcpy(field, value, length);
	field[length] = '\0';
}

// Whether a line of a flatpak-info file is exactly this section header.
static bool flatpakSectionIs(const char* line, size_t length, const char* section)
{
	size_t sectionLength = strlen(section);

	return length == sectionLength && memcmp(line, section, sectionLength) == 0;
}

// One line of a flatpak-info file as key and value. False for anything else: a section header, a
// comment, a line without '=', an empty key, or a key that does not fit its buffer. The blanks
// around the key and the value are not part of them, and a value that does not fit is cut off.
static bool flatpakInfoLine(const char* line, size_t length, char* key, size_t keySize,
	char* value, size_t valueSize)
{
	size_t separator = 0;
	size_t keyLength, valueStart, valueLength;

	while (separator < length && line[separator] != '=')
	{
		if (line[separator] == '#' || line[separator] == ';' || line[separator] == '[')
			return false;
		++separator;
	}
	if (separator >= length)
		return false;

	keyLength = separator;
	while (keyLength > 0 && (line[keyLength - 1] == ' ' || line[keyLength - 1] == '\t'))
		--keyLength;
	if (keyLength == 0 || keyLength >= keySize)
		return false;

	valueStart = separator + 1;
	valueLength = length - valueStart;
	// The line's newline and carriage return come off the value, as do the blanks flatpak may leave
	// around the '=' (it writes none, but a hand-made file is not a reason to report them).
	while (valueLength > 0)
	{
		char last = line[valueStart + valueLength - 1];

		if (last != '\n' && last != '\r' && last != ' ' && last != '\t')
			break;
		--valueLength;
	}
	while (valueLength > 0 && (line[valueStart] == ' ' || line[valueStart] == '\t'))
	{
		++valueStart;
		--valueLength;
	}
	if (valueLength >= valueSize)
		valueLength = valueSize - 1;

	memcpy(key, line, keyLength);
	key[keyLength] = '\0';
	memcpy(value, line + valueStart, valueLength);
	value[valueLength] = '\0';
	return true;
}

// Whether the list `list` (entries separated by `separator`, as flatpak writes `features=multiarch;`
// and `extra-args=--allow=multiarch;`) holds `item` as one of its entries.
static bool flatpakListHas(const char* list, char separator, const char* item)
{
	size_t itemLength = strlen(item);
	const char* entry = list;

	for (;;)
	{
		const char* end = strchr(entry, separator);
		size_t length = end != NULL ? (size_t) (end - entry) : strlen(entry);

		if (length == itemLength && strncmp(entry, item, itemLength) == 0)
			return true;
		if (end == NULL)
			return false;
		entry = end + 1;
	}
}

bool launcherStatusFlatpakInfo(const char* path, struct launcher_flatpak_info* info)
{
	// The description is a few hundred bytes, and a few kilobytes when the run was given a long
	// command line (flatpak records those arguments in it): a fixed read keeps this a plain reader
	// of a file the sandbox wrote.
	static const size_t maxFileSize = 65536;
	enum { SECTION_NONE, SECTION_APPLICATION, SECTION_RUNTIME, SECTION_INSTANCE, SECTION_CONTEXT };
	char* contents;
	FILE* file;
	size_t length, start, i;
	int section = SECTION_NONE;
	bool flatpak = false;

	if (info == NULL)
		return false;
	memset(info, 0, sizeof(*info));

	file = fopen(path, "r");
	if (file == NULL)
		return false;

	contents = malloc(maxFileSize + 1);
	if (contents == NULL)
	{
		fclose(file);
		return false;
	}

	length = fread(contents, 1, maxFileSize, file);
	fclose(file);
	contents[length] = '\0';

	for (start = 0, i = 0; i <= length; ++i)
	{
		char key[64];
		char value[512];
		size_t lineLength;

		if (i != length && contents[i] != '\n')
			continue;

		lineLength = i - start;
		while (lineLength > 0 && contents[start + lineLength - 1] == '\r')
			--lineLength;

		if (lineLength != 0 && contents[start] == '[')
		{
			if (flatpakSectionIs(contents + start, lineLength, "[Application]"))
				section = SECTION_APPLICATION;
			else if (flatpakSectionIs(contents + start, lineLength, "[Runtime]"))
				section = SECTION_RUNTIME;
			else if (flatpakSectionIs(contents + start, lineLength, "[Instance]"))
				section = SECTION_INSTANCE;
			else if (flatpakSectionIs(contents + start, lineLength, "[Context]"))
				section = SECTION_CONTEXT;
			else
				section = SECTION_NONE;

			// One of the sections flatpak writes for a sandbox is what makes it one; anything
			// else at this path is a file that happens to be there.
			if (section != SECTION_NONE)
				flatpak = true;
		}
		else if (lineLength != 0 && flatpakInfoLine(contents + start, lineLength, key, sizeof(key), value, sizeof(value)))
		{
			switch (section)
			{
				case SECTION_APPLICATION:
				case SECTION_RUNTIME:
					if (strcmp(key, "name") == 0)
					{
						flatpakInfoField(info->appId, sizeof(info->appId), value);
						info->runtimeRef = section == SECTION_RUNTIME;
					}
					break;
				case SECTION_INSTANCE:
					if (strcmp(key, "instance-id") == 0)
						flatpakInfoField(info->instanceId, sizeof(info->instanceId), value);
					else if (strcmp(key, "flatpak-version") == 0)
						flatpakInfoField(info->version, sizeof(info->version), value);
					else if (strcmp(key, "extra-args") == 0 && flatpakListHas(value, ';', "--allow=multiarch"))
						info->multiarch = true;
					break;
				case SECTION_CONTEXT:
					if (strcmp(key, "features") == 0 && flatpakListHas(value, ';', "multiarch"))
						info->multiarch = true;
					break;
				default:
					break;
			}
		}

		start = i + 1;
	}

	free(contents);
	return flatpak;
}

static const char* archName(uint32_t cpuType)
{
	switch (cpuType)
	{
		case 7:
			return "i386";
		case 0x01000007:
			return "x86_64";
		case 12:
			return "arm";
		case 0x0100000c:
			return "arm64";
		case 18:
			return "ppc";
		case 0x01000012:
			return "ppc64";
		case 6:
			return "m68k";
		default:
			return NULL;
	}
}

bool launcherStatusFatSlices(const char* path, char* out, size_t size)
{
	unsigned char header[8];
	unsigned char entry[20];
	uint32_t magic, count;
	bool littleEndian = false;
	FILE* file;
	size_t used = 0;

	if (out == NULL || size == 0)
		return false;
	out[0] = '\0';

	if (path == NULL)
		return false;

	file = fopen(path, "rb");
	if (file == NULL)
		return false;

	if (fread(header, 1, sizeof(header), file) != sizeof(header))
	{
		fclose(file);
		return false;
	}

	magic = ((uint32_t) header[0] << 24) | ((uint32_t) header[1] << 16) | ((uint32_t) header[2] << 8) | header[3];

	if (magic == 0xcafebabe || magic == 0xcafebabf)
	{
		littleEndian = false;
	}
	else if (magic == 0xbebafeca || magic == 0xbfbafeca)
	{
		littleEndian = true;
	}
	else
	{
		// A thin Mach-O has one architecture, but not as a slice list: the caller reports the file,
		// not an architecture. Anything else is not a Mach-O.
		fclose(file);
		return false;
	}

	count = littleEndian
		? ((uint32_t) header[4] | ((uint32_t) header[5] << 8) | ((uint32_t) header[6] << 16) | ((uint32_t) header[7] << 24))
		: (((uint32_t) header[4] << 24) | ((uint32_t) header[5] << 16) | ((uint32_t) header[6] << 8) | header[7]);

	for (uint32_t i = 0; i < count && i < LAUNCHER_STATUS_MAX_ITEMS; ++i)
	{
		const char* name;
		uint32_t cpuType;

		if (fread(entry, 1, sizeof(entry), file) != sizeof(entry))
			break;

		cpuType = littleEndian
			? ((uint32_t) entry[0] | ((uint32_t) entry[1] << 8) | ((uint32_t) entry[2] << 16) | ((uint32_t) entry[3] << 24))
			: (((uint32_t) entry[0] << 24) | ((uint32_t) entry[1] << 16) | ((uint32_t) entry[2] << 8) | entry[3]);

		name = archName(cpuType);
		if (name == NULL)
			continue;

		if (used != 0 && used + 2 < size)
			out[used++] = ',';
		if (used + strlen(name) + 1 < size)
		{
			memcpy(out + used, name, strlen(name));
			used += strlen(name);
			out[used] = '\0';
		}
	}

	fclose(file);
	return true;
}

bool launcherStatusJoinList(char* out, size_t size, const char* const* items, size_t count)
{
	size_t used = 0;

	if (size > 0)
		out[0] = '\0';

	if (count == 0)
	{
		if (size == 0)
			return false;
		if (size < sizeof("none"))
			return false;
		memcpy(out, "none", sizeof("none"));
		return true;
	}

	for (size_t i = 0; i < count; ++i)
	{
		int written = snprintf(out + used, size - used, "%s%s", i != 0 ? "," : "", items[i]);

		if (written < 0 || (size_t) written >= size - used)
		{
			if (size > 0)
				out[0] = '\0';
			return false;
		}
		used += (size_t) written;
	}

	return true;
}

bool launcherStatusEmulatorBackends(const char* directory, char* out, size_t size)
{
	static const char prefix[] = "libdarling-";
	DIR* dir;
	struct dirent* entry;
	size_t used = 0;

	if (out == NULL || size == 0)
		return false;
	out[0] = '\0';

	if (directory == NULL)
		return false;

	dir = opendir(directory);
	if (dir == NULL)
		return false;

	while ((entry = readdir(dir)) != NULL)
	{
		const char* name = entry->d_name;
		size_t nameLength = strlen(name);
		size_t middle;

		if (strncmp(name, prefix, sizeof(prefix) - 1) != 0)
			continue;
		if (nameLength <= sizeof(prefix) - 1 + 3 || strcmp(name + nameLength - 3, ".so") != 0)
			continue;

		middle = nameLength - (sizeof(prefix) - 1) - 3;

		if (used != 0 && used + 2 < size)
			out[used++] = ',';
		if (used + middle + 1 < size)
		{
			memcpy(out + used, name + sizeof(prefix) - 1, middle);
			used += middle;
			out[used] = '\0';
		}
	}

	closedir(dir);
	return true;
}
