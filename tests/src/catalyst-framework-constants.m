// CFLAGS: -framework Foundation -framework CoreTelephony -framework Photos -framework MapKit -framework Vision -framework AVFAudio -framework AVFoundation
// Copyright (C) 2026 Lubos Dolezel
//
// Guest test: values of framework constants that the documentation names without giving their values, as
// reported by macOS 26.7.3 (x86_64), black-box observation through dlsym: CoreTelephony's radio access
// technologies and notifications, Photos' result keys, error domain and maximum size, MapKit's directions modes,
// callout notification, world and null rects and the points of interest radius, Vision's image options,
// AVFAudio's port types and AVFoundation's capture constants.
#import <Foundation/Foundation.h>
#import <CoreTelephony/CTTelephonyNetworkInfo.h>
#import <Photos/Photos.h>
#import <MapKit/MapKit.h>
#import <Vision/Vision.h>
#import <AVFAudio/AVFAudio.h>
#import <AVFoundation/AVFoundation.h>
#include <math.h>
#include <float.h>
#include <stdio.h>

static int failures;
static void same(NSString *value, NSString *expected)
{
    BOOL ok = [value isEqualToString:expected];
    printf("%s %s\n", ok ? "PASS" : "FAIL", [expected UTF8String]);
    failures += !ok;
}
static void expect(BOOL ok, const char *label)
{
    printf("%s %s\n", ok ? "PASS" : "FAIL", label);
    failures += !ok;
}

int main(void)
{
    @autoreleasepool {
        same(CTServiceRadioAccessTechnologyDidChangeNotification, @"CTServiceRadioAccessTechnologyDidChangeNotification");
        same(CTRadioAccessTechnologyDidChangeNotification, @"CTRadioAccessTechnologyDidChangeNotification");
        same(CTRadioAccessTechnologyGPRS, @"CTRadioAccessTechnologyGPRS");
        same(CTRadioAccessTechnologyLTE, @"CTRadioAccessTechnologyLTE");
        same(CTRadioAccessTechnologyNRNSA, @"CTRadioAccessTechnologyNRNSA");
        same(CTRadioAccessTechnologyNR, @"CTRadioAccessTechnologyNR");
        same(CTRadioAccessTechnologyeHRPD, @"CTRadioAccessTechnologyeHRPD");

        same(PHImageResultIsInCloudKey, @"PHImageResultIsInCloudKey");
        same(PHImageResultIsDegradedKey, @"PHImageResultIsDegradedKey");
        same(PHImageResultRequestIDKey, @"PHImageResultRequestIDKey");
        same(PHImageCancelledKey, @"PHImageCancelledKey");
        same(PHImageErrorKey, @"PHImageErrorKey");
        same(PHPhotosErrorDomain, @"PHPhotosErrorDomain");
        expect(PHImageManagerMaximumSize.width == -1 && PHImageManagerMaximumSize.height == -1, "PHImageManagerMaximumSize is -1 x -1");

        same(MKAnnotationCalloutInfoDidChangeNotification, @"MKAnnotationCalloutInfoDidChangeNotification");
        same(MKLaunchOptionsDirectionsModeDefault, @"MKLaunchOptionsDirectionsModeDefault");
        same(MKLaunchOptionsDirectionsModeDriving, @"MKLaunchOptionsDirectionsModeDriving");
        same(MKLaunchOptionsDirectionsModeWalking, @"MKLaunchOptionsDirectionsModeWalking");
        same(MKLaunchOptionsDirectionsModeTransit, @"MKLaunchOptionsDirectionsModeTransit");
        expect(isinf(MKMapRectNull.origin.x) && isinf(MKMapRectNull.origin.y) && MKMapRectNull.size.width == 0 && MKMapRectNull.size.height == 0, "MKMapRectNull");
        expect(MKMapRectWorld.origin.x == 0 && MKMapRectWorld.size.width == 268435456 && MKMapRectWorld.size.height == 268435456, "MKMapRectWorld");
        expect(MKMapSizeWorld.width == 268435456 && MKMapSizeWorld.height == 268435456, "MKMapSizeWorld");
        expect(MKPointsOfInterestRequestMaxRadius == 2000, "MKPointsOfInterestRequestMaxRadius");

        same(VNImageOptionProperties, @"VNImageOptionProperties");
        same(VNImageOptionCameraIntrinsics, @"VNImageOptionCameraIntrinsics");
        same(VNImageOptionCIContext, @"VNImageOptionCIContext");

        same(AVAudioSessionPortHeadsetMic, @"MicrophoneWired");
        same(AVAudioSessionPortUSBAudio, @"USBAudio");
        same(AVAudioSessionPortPCI, @"PCI");
        same(AVAudioSessionPortFireWire, @"FireWire");
        same(AVAudioSessionPortVirtual, @"Virtual");
        same(AVAudioSessionPortAVB, @"AVB");
        same(AVAudioSessionPortThunderbolt, @"Thunderbolt");

        same(AVCaptureDeviceSubjectAreaDidChangeNotification, @"AVCaptureDeviceSubjectAreaDidChangeNotification");
        same(AVCaptureSessionPresetInputPriority, @"AVCaptureSessionPresetInputPriority");
        expect(AVCaptureISOCurrent == FLT_MAX, "AVCaptureISOCurrent is FLT_MAX");
    }
    return failures ? 1 : 0;
}
