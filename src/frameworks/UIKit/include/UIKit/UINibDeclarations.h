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
#ifndef UIKIT_UINIBDECLARATIONS_H
#define UIKIT_UINIBDECLARATIONS_H

/* Markers Interface Builder reads in source code; they have no effect on the
 * compiled code.  AppKit defines the same names. */
#ifndef IBOutlet
#define IBOutlet
#endif
#ifndef IBOutletCollection
#define IBOutletCollection(ClassName)
#endif
#ifndef IBAction
#define IBAction void
#endif
#ifndef IBInspectable
#define IBInspectable
#endif
#ifndef IB_DESIGNABLE
#define IB_DESIGNABLE
#endif
#ifndef IBSegueAction
#define IBSegueAction
#endif

#endif
