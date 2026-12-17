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

#ifndef _MODELIO_EXPORTS_H_
#define _MODELIO_EXPORTS_H_

#ifdef __cplusplus
#define MDL_EXTERN extern "C" __attribute__((visibility("default")))
#else
#define MDL_EXTERN extern __attribute__((visibility("default")))
#endif

#define MDL_EXPORT __attribute__((visibility("default")))

#endif /* _MODELIO_EXPORTS_H_ */
