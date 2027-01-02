/*
 This file is part of Darling.

 Copyright (C) 2027 Lubos Dolezel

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

#ifndef SP_ARCHITECTURE_H
#define SP_ARCHITECTURE_H

typedef enum {
    SPArchNone = 0,
    SPArchX86_64 = 1 << 0,
    SPArchARM64 = 1 << 1,
    SPArchI386 = 1 << 2,
    SPArchPowerPC = 1 << 3
} SPArchitecture;

// The current slice wins whenever it fits. The other choices must also be
// present in the application's executable and runnable on this installation.
SPArchitecture SPChoosePaneArchitecture(unsigned pane, SPArchitecture running,
    unsigned application, SPArchitecture native64, unsigned runnable);

#endif
