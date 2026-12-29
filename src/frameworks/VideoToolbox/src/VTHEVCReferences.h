/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Lubos Dolezel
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

#ifndef VT_HEVC_REFERENCES_H
#define VT_HEVC_REFERENCES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct VTHEVCReferences VTHEVCReferences;

VTHEVCReferences *VTHEVCReferencesCreate(void);
void VTHEVCReferencesDestroy(VTHEVCReferences *state);
// Forgets the decoded pictures, not the parameter sets.
void VTHEVCReferencesReset(VTHEVCReferences *state);
void VTHEVCReferencesReadConfiguration(VTHEVCReferences *state, const uint8_t *data, size_t length);
// Takes the NAL units of a sample, each after its length in lengthSize bytes, or after a start code if that is 0.
// Returns true only if a picture in it surely uses a reference picture that was not decoded.
bool VTHEVCReferencesDecode(VTHEVCReferences *state, const uint8_t *data, size_t length, int lengthSize);

#endif
