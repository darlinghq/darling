// SPDX-License-Identifier: GPL-3.0-only
// Allowlist proxy to the real launchd. Default deny: this prevents accidents, it is not a security boundary (PROVENANCE.md, D3).
#include "machsrv.h"
#include <servers/bootstrap.h>
#include <string.h>
#include <strings.h>

int machsrv_allow_load(struct machsrv *s, const char *path)
{
	FILE *f = fopen(path, "r");
	char line[MACHSRV_NAME_LEN + 2];
	if (!f) return -1;
	while (fgets(line, sizeof line, f)) {
		size_t n = strcspn(line, "\n");
		if (n == sizeof line - 1 && !line[n]) { fclose(f); return -1; } // longer than a name can be
		line[n] = 0;
		if (!n || line[0] == '#') continue;
		if (n >= MACHSRV_NAME_LEN || s->nallow == MACHSRV_ALLOW) { fclose(f); return -1; }
		strcpy(s->allow[s->nallow++], line);
	}
	fclose(f);
	return 0;
}

// Names no allowlist can open: Darling's clipboard has the service name of the Mac's own, com.apple.pasteboard.1, and a guest must never reach
// the clipboard of the person at the Mac by it.
static int never(const char *name) { static const char p[] = "com.apple.pasteboard"; return !strncasecmp(name, p, sizeof p - 1); }

mach_port_t machsrv_proxy(struct machsrv *s, const char *name)
{
	int found = 0;
	if (never(name)) return MACH_PORT_NULL;
	for (int i = 0; i < s->nallow; i++)
		if (!strcmp(s->allow[i], name)) found = 1;
	if (!found) return MACH_PORT_NULL;
	mach_port_t p = MACH_PORT_NULL;
	return bootstrap_look_up(bootstrap_port, name, &p) ? MACH_PORT_NULL : p;
}
