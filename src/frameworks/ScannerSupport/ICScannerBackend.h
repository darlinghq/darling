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

// The scanners as ImageCaptureCore and Carbon's ImageCapture see them, without any of their classes: the boundary
// behind which a device daemon could replace the in-process SANE code. It is one private library, so that both share
// the queue and the table of open devices.

#import <Foundation/Foundation.h>
#import "SANEScanner.h"

// The values are those both frameworks use for the unit and pixel types.
typedef NS_ENUM(NSUInteger, ICScannerBackendUnitType) {
    ICScannerBackendUnitFlatbed = 0,
    ICScannerBackendUnitPositiveTransparency = 1,
    ICScannerBackendUnitNegativeTransparency = 2,
    ICScannerBackendUnitDocumentFeeder = 3,
};

typedef NS_ENUM(NSUInteger, ICScannerBackendPixelType) {
    ICScannerBackendPixelBW = 0,
    ICScannerBackendPixelGray = 1,
    ICScannerBackendPixelRGB = 2,
};

// A numeric option of a device that is presented as a range.
@interface ICScannerRange : NSObject {
@public
    double current, minimum, maximum, step;
}
@end

// One functional unit of an open scanner. Lengths are in inches.
@interface ICScannerUnitDescription : NSObject {
@public
    ICScannerBackendUnitType type;
    NSString *source;           // the SANE source, nil when the device has no such option
    NSString *duplexSource;     // of a document feeder that scans both sides
    NSString *lineartMode, *grayMode, *colorMode;   // nil when the device cannot do it
    BOOL lineartByDepth;        // black and white is the gray mode with one bit per pixel
    NSIndexSet *resolutions;
    NSUInteger resolution;      // the device's default
    double width, height;
    ICScannerBackendPixelType pixelDataType;
    ICScannerRange *brightness, *contrast, *threshold;  // nil when the device has none
}
@end

typedef struct {
    NSString *source, *mode;
    int depth;
    NSUInteger resolution;
    double left, top, width, height;    // inches
    double brightness, contrast, threshold;     // NAN leaves the option alone
} ICScanSettings;

// All of the functions below run on this serial queue, which is where every call into SANE is made.
dispatch_queue_t ICScannerBackendQueue(void);

// sane_init() and sane_exit(), counted. NO when libsane or the adapter is missing.
BOOL ICScannerBackendAcquire(void);
void ICScannerBackendRelease(void);

// Dictionaries with the keys "name", "vendor" and "model". While a device is open the list that was read before is
// returned, as some SANE backends do not stand a new search then.
NSArray *ICScannerBackendDevices(void);
// A device can be open once in the process: DARLING_SANE_DEVICE_BUSY for the second user, whichever framework it
// comes through.
int32_t ICScannerBackendOpen(NSString *name, int32_t *handle);
void ICScannerBackendClose(int32_t handle);
BOOL ICScannerBackendHasOpenDevice(void);
// YES from the start of a scan to its end, while the queue is occupied with reading. May be called from any thread.
BOOL ICScannerBackendIsScanning(void);
NSArray *ICScannerBackendDescribe(int32_t handle);

// Applies the settings and starts the first page. Returns a SANE_Status.
int32_t ICScannerBackendStart(int32_t handle, const ICScanSettings *settings);
// Starts the next sheet of a document feeder; DARLING_SANE_NO_DOCS when there is none.
int32_t ICScannerBackendStartNext(int32_t handle);
int32_t ICScannerBackendRead(int32_t handle, SANEImage *image, SANEProgress progress, void *context);
void ICScannerBackendStop(int32_t handle);
