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

#ifndef COREAUDIO_PROGRAM_IDENTITY_H
#define COREAUDIO_PROGRAM_IDENTITY_H
#include <string>

// How the running program introduces itself to the audio server. Servers remember the volume and mute the user gives a
// stream under the application's identifier or, where it has none, under its name. So the identifier is empty for a
// program without a bundle identifier: a made-up one would make all such programs share one volume and mute.
struct ProgramIdentity
{
	std::string name; // the bundle's display name, else the name of the executable
	std::string identifier; // the bundle identifier, or empty
};

const ProgramIdentity& programIdentity();

#endif
