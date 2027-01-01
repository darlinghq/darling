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

#include "SPArchitecture.h"

SPArchitecture SPChoosePaneArchitecture(unsigned pane, SPArchitecture running,
    unsigned application, SPArchitecture native64, unsigned runnable)
{
    if (pane & running)
        return running;

    unsigned choices = pane & application & runnable;
    SPArchitecture other64 = native64 == SPArchX86_64 ? SPArchARM64 : SPArchX86_64;
    if (choices & native64)
        return native64;
    if (choices & other64)
        return other64;
    if (choices & SPArchI386)
        return SPArchI386;
    if (choices & SPArchPowerPC)
        return SPArchPowerPC;
    return SPArchNone;
}
