/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Darling Developers
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Darling is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Darling.  If not, see <http://www.gnu.org/licenses/>.
 */

#include <stdbool.h>

// Of the 32 pairs probed on macOS 26.1 (black-box probe P35), these 15 answered YES; the rest, and an
// unknown feature, answered NO. Unprobed features answer NO here. NULL arguments answer NO and the
// match is exact: both are Darling's choice (not probed on macOS).
static const struct { const char *domain; const char *feature; } enabled_by_default[] = {
	{ "CoreFoundation", "CFStringROM" },
	{ "ExchangeSyncMac", "notesExchangeSync" },
	{ "Foundation", "NSSwiftURL" },
	{ "Link", "viewActions" },
	{ "Notes", "AppShortcuts" },
	{ "Notes", "CollapsibleSections" },
	{ "Notes", "LockedNotesV1Neo" },
	{ "Notes", "MacSelectionStateTracking" },
	{ "Notes", "Math" },
	{ "Notes", "RealtimeCollaboration" },
	{ "Notes", "TextKit2" },
	{ "Spotlight", "SpotlightKnowledgePreExtraction" },
	{ "Spotlight", "VectorIndex" },
	{ "TelephonyUtilities", "sharePlayLite" },
	{ "UserNotifications", "UserNotificationsCoreDesktop" },
};

// Local helper instead of strcmp so this tiny library takes no new link dependency on libsystem_c.
static bool same_string(const char *a, const char *b)
{
	while (*a && *a == *b) {
		a++;
		b++;
	}
	return *a == *b;
}

__attribute__((visibility("default")))
bool _os_feature_enabled_impl(const char *domain, const char *feature)
{
	if (!domain || !feature)
		return false;

	for (unsigned long i = 0; i < sizeof(enabled_by_default) / sizeof(enabled_by_default[0]); i++) {
		if (same_string(domain, enabled_by_default[i].domain) && same_string(feature, enabled_by_default[i].feature))
			return true;
	}
	return false;
}
