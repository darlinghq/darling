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

// The host's SANE scanners, through libdarling-sane.so (src/startup/mldr/host-sane). The one piece that
// ImageCaptureCore and the TWAIN data source share; each links its own copy, and the adapter counts the users of
// sane_init().

#import <Foundation/Foundation.h>
#include <darling-native-sane.h>

// The adapter's functions, resolved through the host loader. NULL when the adapter or libsane is missing.
typedef struct {
    __typeof__(darling_sane_available) *available;
    __typeof__(darling_sane_init) *init;
    __typeof__(darling_sane_exit) *exit;
    __typeof__(darling_sane_get_devices) *get_devices;
    __typeof__(darling_sane_get_device) *get_device;
    __typeof__(darling_sane_open) *open;
    __typeof__(darling_sane_close) *close;
    __typeof__(darling_sane_find_option) *find_option;
    __typeof__(darling_sane_option_string) *option_string;
    __typeof__(darling_sane_get_value) *get_value;
    __typeof__(darling_sane_set_value) *set_value;
    __typeof__(darling_sane_get_string) *get_string;
    __typeof__(darling_sane_set_string) *set_string;
    __typeof__(darling_sane_start) *start;
    __typeof__(darling_sane_get_parameters) *get_parameters;
    __typeof__(darling_sane_read) *read;
    __typeof__(darling_sane_cancel) *cancel;
} SANEHost;

const SANEHost *SANEHostLibrary(void);

// Numeric options, with SANE_Fixed values converted.
BOOL SANEFindOption(int32_t handle, const char *name, DarlingSANEOption *option);
double SANEValue(const DarlingSANEOption *option, int32_t word);
double SANEGetValue(int32_t handle, const char *name, double fallback);
// Sets the option to the value closest to `value` that its constraint allows; returns what is then in effect.
double SANESetValue(int32_t handle, const char *name, double value);
NSArray *SANEStringList(int32_t handle, const char *name);
NSString *SANEGetString(int32_t handle, const char *name);
BOOL SANESetString(int32_t handle, const char *name, NSString *value);

// An image with rows padded to 32 bits, as TWAIN memory transfers give them. One bit per pixel images have 0 for
// black (TWPF_CHOCOLATE); 24 bit images are red, green, blue.
typedef struct {
    int width;
    int height;
    int bitsPerPixel;
    size_t bytesPerRow;
    uint8_t *pixels;    // bytesPerRow * height bytes, released with free()
} SANEImage;

// Called while a page is read, with the number of bytes received and expected (0 when the length is not known in
// advance). Returning NO abandons the page with DARLING_SANE_CANCELLED.
typedef BOOL (*SANEProgress)(void *context, size_t received, size_t expected);

// Reads the image of the scan that was started and leaves the scan open, so that the next sane_start() gives the next
// page of a document feeder. The caller ends the scan with cancel(). Returns a SANE_Status.
int32_t SANEReadPage(int32_t handle, SANEImage *image, SANEProgress progress, void *context);

// Reads the image of the scan that was started and ends the scan. Returns a SANE_Status.
int32_t SANEReadImage(int32_t handle, SANEImage *image);
