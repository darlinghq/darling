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

#import <Foundation/Foundation.h>

/*
 * QUIRK: -[NSURL ls_preferredLocalizations] and -[NSURL ls_setPreferredLocalizations:] are LaunchServices SPI (a
 * category of NSURL that no SDK header declares).  The getter answers nil for every URL, and keeps answering nil
 * after the setter was sent, whatever the setter was given.  Xcode's document controller sends the getter to the URL
 * of a container it is about to open and stops with an unrecognized-selector exception when nothing answers it, so
 * Darling's own LaunchServices has to have both selectors.
 * Evidence: black-box observation through the public ObjC runtime and objc_msgSend (tier 2) on macOS 10.14.4 and
 * 26.7.3: both selectors exist and live in LaunchServices; the getter returned nil for the URL of an application
 * bundle, of a bundle created for the probe, a plain directory, a directory with a package extension, a regular
 * file, a missing file and an http URL, for URLs handed out by NSWorkspace and by LSCopyApplicationURLsForURL, and
 * after ls_setPreferredLocalizations: with an array of language codes (also on a copy of the URL).  Nothing is known
 * about what the getter answers for a URL that LaunchServices itself made, so none of that is invented here.
 * Affected: Darling's own LaunchServices only; with LaunchServices imported from a macOS dyld shared cache the Apple
 * implementation answers it.
 * Test: tests/src/launchservices_url_preferred_localizations.m.
 */
@implementation NSURL (DarlingLaunchServices)

- (NSArray<NSString *> *) ls_preferredLocalizations
{
	return nil;
}

- (void) ls_setPreferredLocalizations: (NSArray<NSString *> *) localizations
{
}

@end
