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
 * QUIRK: -[NSURL ls_preferredLocalizations] answers the localizations of the
 * bundle the URL names, in the caller's preference order, and an empty array
 * for a URL that is not a bundle.  The selector is LaunchServices SPI, not
 * public API, and it is not declared in any SDK header; Xcode's document
 * controller sends it to the URL of a container it is about to open and stops
 * with an unrecognized-selector exception when nothing answers it.
 * Evidence: black-box observation of Xcode 26.3 on Darling (tier 2, recorded in
 * darlinghq/darling#3466 — the exception -[NSURL ls_preferredLocalizations]:
 * unrecognized selector, and the decision to answer it through the public
 * NSBundle API).  Not documented anywhere; no Apple source was consulted.
 * Affected: Darling's own LaunchServices only; with LaunchServices imported
 * from a macOS dyld shared cache the Apple implementation answers it.
 * Test: tests/launchservices-url-preferred-localizations.m.
 */
@implementation NSURL (DarlingLaunchServices)

- (NSArray<NSString *> *) ls_preferredLocalizations
{
	NSBundle *bundle = [NSBundle bundleWithURL: self];

	// A URL with no bundle behind it has no localizations; callers expect an
	// array, and an empty one makes them fall back instead of sending another
	// message that nothing answers.
	if (bundle == nil)
		return @[];

	return [bundle preferredLocalizations];
}

@end
