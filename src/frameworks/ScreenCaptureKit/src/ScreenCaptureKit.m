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

#import <ScreenCaptureKit/ScreenCaptureKit.h>
#import <CoreVideo/CoreVideo.h>

#include <dispatch/dispatch.h>
#include <errno.h>
#include <math.h>
#include <string.h>
#include <unistd.h>

#import <CoreGraphics/CGDisplayStream.h>
#import <CoreGraphics/CGSWindow.h>
#import <IOSurface/IOSurfaceRef.h>
#import <LaunchServices/LaunchServicesPriv.h>

NSString *const SCStreamErrorDomain = @"com.apple.ScreenCaptureKit.SCStreamErrorDomain";

SCStreamFrameInfo const SCStreamFrameInfoStatus = @"Status";
SCStreamFrameInfo const SCStreamFrameInfoDisplayTime = @"DisplayTime";
SCStreamFrameInfo const SCStreamFrameInfoScaleFactor = @"ScaleFactor";
SCStreamFrameInfo const SCStreamFrameInfoContentScale = @"ContentScale";
SCStreamFrameInfo const SCStreamFrameInfoContentRect = @"ContentRect";
SCStreamFrameInfo const SCStreamFrameInfoBoundingRect = @"BoundingRect";
SCStreamFrameInfo const SCStreamFrameInfoScreenRect = @"ScreenRect";
SCStreamFrameInfo const SCStreamFrameInfoDirtyRects = @"DirtyRects";
SCStreamFrameInfo const SCStreamFrameInfoPresenterOverlayContentRect = @"PresenterOverlayContentRect";

@interface SCRunningApplication ()
@property (readwrite, copy) NSString *bundleIdentifier;
@property (readwrite, copy) NSString *applicationName;
@property (readwrite) pid_t processID;
@end

@interface SCWindow ()
@property (readwrite) CGWindowID windowID;
@property (readwrite) CGRect frame;
@property (readwrite, copy) NSString *title;
@property (readwrite) NSInteger windowLayer;
@property (readwrite, retain) SCRunningApplication *owningApplication;
@property (readwrite, getter=isOnScreen) BOOL onScreen;
@property (readwrite, getter=isActive) BOOL active;
@end

@interface SCDisplay ()
@property (readwrite) CGDirectDisplayID displayID;
@property (readwrite) NSInteger width;
@property (readwrite) NSInteger height;
@property (readwrite) CGRect frame;
@end

@interface SCShareableContent ()
@property (readwrite, retain) NSArray<SCWindow *> *windows;
@property (readwrite, retain) NSArray<SCDisplay *> *displays;
@property (readwrite, retain) NSArray<SCRunningApplication *> *applications;
@end

@interface SCContentFilter () {
@public
    SCDisplay *_targetDisplay;
    SCWindow *_targetWindow;
    NSArray *_filterIncludedWindows;
    NSArray *_filterExcludedWindows;
    NSArray *_filterIncludedApplications;
    NSArray *_filterExcludedApplications;
    BOOL _unsupportedFilter;
}
@property (readwrite) CGRect contentRect;
@property (readwrite) float pointPixelScale;
@property (readwrite) SCShareableContentStyle style;
@property (readwrite) SCStreamType streamType;
@property (readwrite, retain) NSArray<SCRunningApplication *> *includedApplications;
@property (readwrite, retain) NSArray<SCDisplay *> *includedDisplays;
@property (readwrite, retain) NSArray<SCWindow *> *includedWindows;
- (instancetype)initWithDisplay:(SCDisplay *)display
                          window:(SCWindow *)window
                           style:(SCShareableContentStyle)style
                     includeMenu:(BOOL)includeMenu;
@end

@interface SCStreamConfiguration ()
- (void)setDefaults;
@end

@interface DarlingScreenCaptureOutput : NSObject
@property (nonatomic, retain) id<SCStreamOutput> output;
@property (nonatomic) SCStreamOutputType type;
@property (nonatomic, retain) dispatch_queue_t queue;
@end

@implementation DarlingScreenCaptureOutput

- (void)dealloc
{
    [_output release];
    if (_queue != NULL)
        dispatch_release(_queue);
    [super dealloc];
}

@end

@interface SCStream () {
@public
    SCContentFilter *_filter;
    SCStreamConfiguration *_configuration;
    id<SCStreamDelegate> _delegate;
    NSMutableArray *_outputs;
    BOOL _capturing;
    CGDisplayStreamRef _displayStream;
    CGDisplayStreamRef _startingStream; /* inside CGDisplayStreamStart(), whose caller ends it if it was stopped meanwhile */
    NSNumber *_streamedWindow;
    /* Starts and updates run here, in the order of the calls. A start may wait for the user, so a stop does not run
     * here: it takes effect in the call, and a start that was called before it sees that _stops has changed. */
    dispatch_queue_t _startQueue;
    unsigned _stops;
    unsigned _pendingStarts; /* called and not finished, since the last stop */
    dispatch_group_t _callbacks; /* the output callbacks that are running; the handler of a stop waits for them */
}
- (unsigned)announceStart;
- (NSError *)startCaptureSynchronously:(unsigned)stops;
- (void)stopCaptureSynchronously;
- (BOOL)restartCaptureWithError:(NSError **)error;
@end

static NSError *SCMakeError(NSInteger code, NSString *description)
{
    return [NSError errorWithDomain:SCStreamErrorDomain
                               code:code
                           userInfo:description != nil
                               ? @{ NSLocalizedDescriptionKey: description }
                               : nil];
}

static NSError *SCDeniedError(void)
{
    return SCMakeError(SCStreamErrorUserDeclined,
        @"Screen recording was not permitted by the desktop portal.");
}

static NSError *SCStoppedError(void)
{
    return SCMakeError(SCStreamErrorUserStopped, @"The stream was stopped before it had started.");
}

static NSError *SCUnavailableError(void)
{
    return SCMakeError(SCStreamErrorUserDeclined,
        @"Screen capture is not available in this Darling build.");
}

static NSError *SCPortalError(int result)
{
    if (result == -EACCES)
        return SCDeniedError();
    return SCMakeError(SCStreamErrorFailedToStart,
        [NSString stringWithFormat:@"The screen-cast stream could not be started (%d).", result]);
}

static void SCDispatchErrorCompletion(void (^handler)(NSError *), NSError *error)
{
    if (handler == nil)
        return;
    void (^block)(NSError *) = [handler copy];
    NSError *copiedError = [error retain];
    dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
        block(copiedError);
        [copiedError release];
        [block release];
    });
}

static void SCDispatchContentCompletion(void (^handler)(SCShareableContent *, NSError *),
                                        SCShareableContent *content, NSError *error)
{
    if (handler == nil)
        return;
    void (^block)(SCShareableContent *, NSError *) = [handler copy];
    SCShareableContent *copiedContent = [content retain];
    NSError *copiedError = [error retain];
    dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
        block(copiedContent, copiedError);
        [copiedContent release];
        [copiedError release];
        [block release];
    });
}

static void SCDispatchScreenshotErrorCompletion(void (^handler)(id, NSError *), NSError *error)
{
    if (handler == nil)
        return;
    void (^block)(id, NSError *) = [handler copy];
    NSError *copiedError = [error retain];
    dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
        block(nil, copiedError);
        [copiedError release];
        [block release];
    });
}

/* The windows that streams of this process capture on their own, once for each stream. */
static NSCountedSet *SCStreamedWindows(void)
{
    static NSCountedSet *windows;
    static dispatch_once_t once;

    dispatch_once(&once, ^{
        windows = [[NSCountedSet alloc] init];
    });
    return windows;
}

/* Notes the window that a stream captures from now on, nil when it captures none. */
static void SCSetStreamedWindow(SCStream *stream, SCWindow *window)
{
    NSCountedSet *windows = SCStreamedWindows();

    @synchronized (windows) {
        if (stream->_streamedWindow != nil)
            [windows removeObject: stream->_streamedWindow];
        [stream->_streamedWindow release];
        stream->_streamedWindow = window != nil ? [@(window.windowID) retain] : nil;
        if (stream->_streamedWindow != nil)
            [windows addObject: stream->_streamedWindow];
    }
}

/* The application of a process, added to the list when it is not there yet. Its display name and
 * bundle identifier come from LaunchServices; neither property is optional, so one that is not
 * known is empty. */
static SCRunningApplication *SCApplicationForPID(NSMutableArray<SCRunningApplication *> *applications, pid_t pid)
{
    SCRunningApplication *application;
    LSASNRef asn;
    NSString *name, *identifier;

    for (SCRunningApplication *existing in applications) {
        if (existing.processID == pid)
            return existing;
    }

    asn = _LSASNCreateWithPid(NULL, pid);
    name = [(id) _LSCopyApplicationInformationItem(kLSDefaultSessionID, asn, _kLSDisplayNameKey) autorelease];
    /* A program can also carry its Info.plist in its executable, which only the process itself sees. */
    identifier = pid == getpid() ? [[NSBundle mainBundle] bundleIdentifier]
        : [(id) _LSCopyApplicationInformationItem(kLSDefaultSessionID, asn, kCFBundleIdentifierKey) autorelease];
    CFRelease(asn);

    application = [[[SCRunningApplication alloc] init] autorelease];
    application.processID = pid;
    application.applicationName = name != nil ? name : @"";
    application.bundleIdentifier = identifier != nil ? identifier : @"";
    [applications addObject: application];
    return application;
}

static SCDisplay *SCDisplayForID(CGDirectDisplayID displayID)
{
    CGRect bounds = CGDisplayBounds(displayID);
    SCDisplay *display;

    if (CGRectIsEmpty(bounds))
        return nil;
    display = [[[SCDisplay alloc] init] autorelease];
    display.displayID = displayID;
    display.frame = bounds;
    display.width = (NSInteger) bounds.size.width;
    display.height = (NSInteger) bounds.size.height;
    return display;
}

static SCDisplay *SCDisplayContainingRect(CGRect rect)
{
    CGDirectDisplayID displays[32];
    uint32_t count = 0;

    if (CGGetDisplaysWithRect(rect, 32, displays, &count) != kCGErrorSuccess || count == 0)
        return SCDisplayForID(CGMainDisplayID());
    return SCDisplayForID(displays[0]);
}

static NSArray<SCDisplay *> *SCActiveDisplays(void)
{
    CGDirectDisplayID displays[32];
    uint32_t count = 0;
    NSMutableArray *result = [NSMutableArray array];

    if (CGGetActiveDisplayList(32, displays, &count) != kCGErrorSuccess)
        return result;
    for (uint32_t i = 0; i < count; i++) {
        SCDisplay *display = SCDisplayForID(displays[i]);
        if (display != nil)
            [result addObject: display];
    }
    if ([result count] == 0) {
        SCDisplay *main = SCDisplayForID(CGMainDisplayID());
        if (main != nil)
            [result addObject: main];
    }
    return result;
}

static SCShareableContent *SCBuildContent(BOOL excludeDesktopWindows, BOOL onScreenWindowsOnly,
                                          pid_t onlyProcess)
{
    CGWindowListOption options = kCGWindowListOptionAll;
    CFArrayRef rawWindows;
    NSArray *windowInfo;
    NSMutableArray *windows = [NSMutableArray array];
    NSMutableArray *applications = [NSMutableArray array];
    SCShareableContent *content;

    if (onScreenWindowsOnly)
        options |= kCGWindowListOptionOnScreenOnly;
    if (excludeDesktopWindows)
        options |= kCGWindowListExcludeDesktopElements;

    rawWindows = CGWindowListCopyWindowInfo(options, kCGNullWindowID);
    windowInfo = rawWindows != NULL ? [(NSArray *) rawWindows autorelease] : [NSArray array];
    for (NSDictionary *info in windowInfo) {
        NSNumber *number = [info objectForKey: (id) kCGWindowNumber];
        NSNumber *owner = [info objectForKey: (id) kCGWindowOwnerPID];
        NSDictionary *bounds = [info objectForKey: (id) kCGWindowBounds];
        SCWindow *window;
        CGRect frame = CGRectZero;

        if (![number isKindOfClass: [NSNumber class]])
            continue;
        if (onlyProcess != 0 && (![owner isKindOfClass: [NSNumber class]]
                || [owner integerValue] != onlyProcess))
            continue;
        if (bounds != nil)
            CGRectMakeWithDictionaryRepresentation((CFDictionaryRef) bounds, &frame);

        window = [[[SCWindow alloc] init] autorelease];
        window.windowID = (CGWindowID) [number unsignedLongLongValue];
        window.frame = frame;
        window.title = [info objectForKey: (id) kCGWindowName];
        {
            NSNumber *layer = [info objectForKey: (id) kCGWindowLayer];
            window.windowLayer = [layer isKindOfClass: [NSNumber class]] ? [layer integerValue] : 0;
        }
        window.onScreen = [[info objectForKey: (id) kCGWindowIsOnscreen] boolValue];
        /* A window is active while it is being streamed. The streams of other processes are not known. */
        @synchronized (SCStreamedWindows()) {
            window.active = [SCStreamedWindows() containsObject: @(window.windowID)];
        }
        if ([owner isKindOfClass: [NSNumber class]])
            window.owningApplication = SCApplicationForPID(applications, (pid_t) [owner integerValue]);
        [windows addObject: window];
    }

    content = [[[SCShareableContent alloc] init] autorelease];
    content.windows = windows;
    content.displays = SCActiveDisplays();
    content.applications = applications;
    return content;
}

@implementation SCRunningApplication

@synthesize bundleIdentifier = _bundleIdentifier, applicationName = _applicationName, processID = _processID;

- (void)dealloc
{
    [_bundleIdentifier release];
    [_applicationName release];
    [super dealloc];
}

@end

@implementation SCWindow

@synthesize windowID = _windowID, frame = _frame, title = _title, windowLayer = _windowLayer,
    owningApplication = _owningApplication, onScreen = _onScreen, active = _active;

- (void)dealloc
{
    [_title release];
    [_owningApplication release];
    [super dealloc];
}

@end

@implementation SCDisplay

@synthesize displayID = _displayID, width = _width, height = _height, frame = _frame;

@end

@implementation SCShareableContent

@synthesize windows = _windows, displays = _displays, applications = _applications;

- (void)dealloc
{
    [_windows release];
    [_displays release];
    [_applications release];
    [super dealloc];
}

+ (void)getShareableContentWithCompletionHandler:(void (^)(SCShareableContent *, NSError *))completionHandler
{
    SCDispatchContentCompletion(completionHandler, SCBuildContent(NO, NO, 0), nil);
}

+ (void)getCurrentProcessShareableContentWithCompletionHandler:(void (^)(SCShareableContent *, NSError *))completionHandler
{
    SCDispatchContentCompletion(completionHandler,
        SCBuildContent(NO, NO, [[NSProcessInfo processInfo] processIdentifier]), nil);
}

+ (void)getShareableContentExcludingDesktopWindows:(BOOL)excludeDesktopWindows
                                onScreenWindowsOnly:(BOOL)onScreenWindowsOnly
                                  completionHandler:(void (^)(SCShareableContent *, NSError *))completionHandler
{
    SCDispatchContentCompletion(completionHandler,
        SCBuildContent(excludeDesktopWindows, onScreenWindowsOnly, 0), nil);
}

@end

@implementation SCContentFilter

@synthesize contentRect = _contentRect, pointPixelScale = _pointPixelScale, style = _style,
    streamType = _streamType, includeMenuBar = _includeMenuBar,
    includedApplications = _includedApplications, includedDisplays = _includedDisplays,
    includedWindows = _includedWindows, cameraEnabled = _cameraEnabled,
    microphoneEnabled = _microphoneEnabled;

- (instancetype)initWithDisplay:(SCDisplay *)display
                          window:(SCWindow *)window
                           style:(SCShareableContentStyle)style
                     includeMenu:(BOOL)includeMenu
{
    self = [super init];
    if (self == nil)
        return nil;

    _targetDisplay = [display retain];
    _targetWindow = [window retain];
    _style = style;
    _streamType = window != nil ? SCStreamTypeWindow : SCStreamTypeDisplay;
    _includeMenuBar = includeMenu;
    _pointPixelScale = 1;
    _contentRect = window != nil ? window.frame : display.frame;
    return self;
}

- (instancetype)initWithDesktopIndependentWindow:(SCWindow *)window
{
    SCDisplay *display = nil;

    if (window != nil)
        display = SCDisplayContainingRect(window.frame);
    return [self initWithDisplay: display window: window style: SCShareableContentStyleWindow
                    includeMenu: NO];
}

- (instancetype)initWithDisplay:(SCDisplay *)display excludingWindows:(NSArray *)excluded
{
    self = [self initWithDisplay: display window: nil style: SCShareableContentStyleDisplay
                    includeMenu: NO];
    if (self != nil)
        _filterExcludedWindows = [excluded copy];
    return self;
}

- (instancetype)initWithDisplay:(SCDisplay *)display includingWindows:(NSArray *)included
{
    self = [self initWithDisplay: display window: nil style: SCShareableContentStyleDisplay
                    includeMenu: NO];
    if (self == nil)
        return nil;
    _filterIncludedWindows = [included copy];
    self.includedWindows = included;
    _unsupportedFilter = YES;
    return self;
}

- (instancetype)initWithDisplay:(SCDisplay *)display
             includingApplications:(NSArray *)applications
                  exceptingWindows:(NSArray *)exceptingWindows
{
    self = [self initWithDisplay: display window: nil style: SCShareableContentStyleApplication
                    includeMenu: NO];
    if (self != nil) {
        _filterIncludedApplications = [applications copy];
        _filterExcludedWindows = [exceptingWindows copy];
        _unsupportedFilter = YES;
    }
    return self;
}

- (instancetype)initWithDisplay:(SCDisplay *)display
             excludingApplications:(NSArray *)applications
                  exceptingWindows:(NSArray *)exceptingWindows
{
    self = [self initWithDisplay: display window: nil style: SCShareableContentStyleDisplay
                    includeMenu: NO];
    if (self != nil) {
        _filterExcludedApplications = [applications copy];
        _filterExcludedWindows = [exceptingWindows copy];
    }
    return self;
}

- (id)copyWithZone:(NSZone *)zone
{
    SCContentFilter *copy = [[[self class] allocWithZone: zone] initWithDisplay: _targetDisplay
        window: _targetWindow style: _style includeMenu: _includeMenuBar];

    if (copy == nil)
        return nil;
    copy->_contentRect = _contentRect;
    copy->_pointPixelScale = _pointPixelScale;
    copy->_streamType = _streamType;
    copy->_filterIncludedWindows = [_filterIncludedWindows copy];
    copy->_filterExcludedWindows = [_filterExcludedWindows copy];
    copy->_filterIncludedApplications = [_filterIncludedApplications copy];
    copy->_filterExcludedApplications = [_filterExcludedApplications copy];
    copy->_unsupportedFilter = _unsupportedFilter;
    copy->_includedApplications = [_includedApplications retain];
    copy->_includedDisplays = [_includedDisplays retain];
    copy->_includedWindows = [_includedWindows retain];
    copy->_cameraEnabled = _cameraEnabled;
    copy->_microphoneEnabled = _microphoneEnabled;
    return copy;
}

- (void)dealloc
{
    [_targetDisplay release];
    [_targetWindow release];
    [_filterIncludedWindows release];
    [_filterExcludedWindows release];
    [_filterIncludedApplications release];
    [_filterExcludedApplications release];
    [_includedApplications release];
    [_includedDisplays release];
    [_includedWindows release];
    [super dealloc];
}

@end

@implementation SCStreamConfiguration

- (instancetype)init
{
    self = [super init];
    if (self != nil)
        [self setDefaults];
    return self;
}

- (void)setDefaults
{
    _pixelFormat = kCVPixelFormatType_32BGRA;
    _scalesToFit = YES;
    _preservesAspectRatio = YES;
    _queueDepth = 3;
    _minimumFrameInterval = kCMTimeInvalid;
    _captureResolution = SCCaptureResolutionAutomatic;
    _captureDynamicRange = SCCaptureDynamicRangeSDR;
}

@synthesize width = _width, height = _height, minimumFrameInterval = _minimumFrameInterval,
    pixelFormat = _pixelFormat, scalesToFit = _scalesToFit, sourceRect = _sourceRect,
    destinationRect = _destinationRect, queueDepth = _queueDepth, showsCursor = _showsCursor,
    capturesAudio = _capturesAudio, sampleRate = _sampleRate, channelCount = _channelCount,
    excludesCurrentProcessAudio = _excludesCurrentProcessAudio, streamName = _streamName,
    backgroundColor = _backgroundColor, colorSpaceName = _colorSpaceName,
    colorMatrix = _colorMatrix, captureResolution = _captureResolution,
    captureDynamicRange = _captureDynamicRange, preservesAspectRatio = _preservesAspectRatio,
    shouldBeOpaque = _shouldBeOpaque, ignoreShadowsDisplay = _ignoreShadowsDisplay,
    ignoreShadowsSingleWindow = _ignoreShadowsSingleWindow,
    ignoreGlobalClipDisplay = _ignoreGlobalClipDisplay,
    ignoreGlobalClipSingleWindow = _ignoreGlobalClipSingleWindow,
    includeChildWindows = _includeChildWindows, captureMicrophone = _captureMicrophone,
    microphoneCaptureDeviceID = _microphoneCaptureDeviceID, showMouseClicks = _showMouseClicks;

- (id)copyWithZone:(NSZone *)zone
{
    SCStreamConfiguration *copy = [[[self class] allocWithZone: zone] init];

    if (copy == nil)
        return nil;
    copy->_width = _width;
    copy->_height = _height;
    copy->_minimumFrameInterval = _minimumFrameInterval;
    copy->_pixelFormat = _pixelFormat;
    copy->_scalesToFit = _scalesToFit;
    copy->_sourceRect = _sourceRect;
    copy->_destinationRect = _destinationRect;
    copy->_queueDepth = _queueDepth;
    copy->_showsCursor = _showsCursor;
    copy->_capturesAudio = _capturesAudio;
    copy->_sampleRate = _sampleRate;
    copy->_channelCount = _channelCount;
    copy->_excludesCurrentProcessAudio = _excludesCurrentProcessAudio;
    copy->_streamName = [_streamName copy];
    copy->_backgroundColor = _backgroundColor;
    copy->_colorSpaceName = _colorSpaceName;
    copy->_colorMatrix = _colorMatrix;
    copy->_captureResolution = _captureResolution;
    copy->_captureDynamicRange = _captureDynamicRange;
    copy->_preservesAspectRatio = _preservesAspectRatio;
    copy->_shouldBeOpaque = _shouldBeOpaque;
    copy->_ignoreShadowsDisplay = _ignoreShadowsDisplay;
    copy->_ignoreShadowsSingleWindow = _ignoreShadowsSingleWindow;
    copy->_ignoreGlobalClipDisplay = _ignoreGlobalClipDisplay;
    copy->_ignoreGlobalClipSingleWindow = _ignoreGlobalClipSingleWindow;
    copy->_includeChildWindows = _includeChildWindows;
    copy->_captureMicrophone = _captureMicrophone;
    copy->_microphoneCaptureDeviceID = [_microphoneCaptureDeviceID copy];
    copy->_showMouseClicks = _showMouseClicks;
    return copy;
}

- (void)dealloc
{
    [_streamName release];
    [_microphoneCaptureDeviceID release];
    [super dealloc];
}

@end

@implementation SCRecordingOutputConfiguration

@synthesize outputURL = _outputURL, videoCodecType = _videoCodecType, outputFileType = _outputFileType;

- (void)dealloc
{
    [_outputURL release];
    [_videoCodecType release];
    [_outputFileType release];
    [super dealloc];
}

@end

@implementation SCRecordingOutput

- (instancetype)initWithConfiguration:(SCRecordingOutputConfiguration *)recordingOutputConfiguration delegate:(id<SCRecordingOutputDelegate>)delegate
{
    (void) recordingOutputConfiguration;
    (void) delegate;
    return [super init];
}

@end

static BOOL SCPixelFormatIsSupported(OSType format)
{
    switch (format) {
        case kCVPixelFormatType_32BGRA:
        case kCVPixelFormatType_32RGBA:
        case kCVPixelFormatType_32ARGB:
        case kCVPixelFormatType_32ABGR:
        case kCVPixelFormatType_ARGB2101010LEPacked:
            return YES;
        default:
            return NO;
    }
}

static CGRect SCSourceRect(SCContentFilter *filter, SCStreamConfiguration *configuration, CGRect *displayBounds,
                           CGDirectDisplayID *displayID)
{
    CGRect bounds = CGRectZero;
    CGRect source = [filter contentRect];
    CGDirectDisplayID display = CGMainDisplayID();

    if (filter->_targetWindow != nil) {
        CGRect windowFrame = filter->_targetWindow.frame;
        CGDirectDisplayID displays[32];
        uint32_t count = 0;

        /* A window is captured beyond the displays as well. */
        if (CGGetDisplaysWithRect(windowFrame, 32, displays, &count) == kCGErrorSuccess && count > 0)
            display = displays[0];
        bounds = CGDisplayBounds(display);
    } else if (filter->_targetDisplay != nil) {
        { display = filter->_targetDisplay.displayID; bounds = CGDisplayBounds(display); }
    } else {
        bounds = CGDisplayBounds(CGMainDisplayID());
    }
    if (CGRectIsEmpty(bounds)) {
        *displayBounds = CGRectZero;
        if (displayID != NULL)
            *displayID = display;
        return CGRectZero;
    }

    if (!CGRectIsEmpty(configuration.sourceRect)) {
        source = CGRectMake(source.origin.x + configuration.sourceRect.origin.x,
            source.origin.y + configuration.sourceRect.origin.y,
            configuration.sourceRect.size.width, configuration.sourceRect.size.height);
    }
    if (filter->_targetWindow == nil)
        source = CGRectIntersection(source, bounds);
    if (CGRectIsNull(source))
        source = CGRectZero;

    *displayBounds = bounds;
    if (displayID != NULL)
        *displayID = display;
    return source;
}

static CGSize SCOutputSize(SCStreamConfiguration *configuration, CGRect source)
{
    return CGSizeMake(configuration.width > 0 ? configuration.width : source.size.width,
        configuration.height > 0 ? configuration.height : source.size.height);
}

/* Where the display stream draws the source in a frame: in the destination rectangle, which is the
 * whole frame by default, or in the middle of it when the source keeps its proportions. */
static CGRect SCContentRect(SCStreamConfiguration *configuration, CGRect source)
{
    CGSize size = SCOutputSize(configuration, source);
    CGRect frame = CGRectMake(0, 0, size.width, size.height);
    CGRect content = CGRectIsEmpty(configuration.destinationRect) ? frame : configuration.destinationRect;

    if (configuration.preservesAspectRatio) {
        CGFloat scale = MIN(content.size.width / source.size.width, content.size.height / source.size.height);

        content = CGRectInset(content, (content.size.width - source.size.width * scale) / 2,
            (content.size.height - source.size.height * scale) / 2);
    }
    return CGRectIntersection(content, frame);
}

/* A rectangle in the attachments of a frame is a dictionary that CGRectMakeWithDictionaryRepresentation() reads. */
static void SCSetRectAttachment(CFMutableDictionaryRef attachment, SCStreamFrameInfo key, CGRect rect)
{
    CFDictionaryRef dictionary = CGRectCreateDictionaryRepresentation(rect);

    CFDictionarySetValue(attachment, (CFStringRef) key, dictionary);
    CFRelease(dictionary);
}

/* Copies a delivered display-stream surface into a new pixel buffer and wraps
 * it in a sample buffer. The surface belongs to the display stream's pool and
 * is only reserved for the duration of the frame handler, so the copy is what
 * lets the client keep the sample. */
static CMSampleBufferRef SCCreateScreenSampleBuffer(SCStreamConfiguration *configuration, IOSurfaceRef surface,
                                                    uint64_t displayTime, CGDisplayStreamUpdateRef update,
                                                    CGRect source)
{
    CGSize outputSize = SCOutputSize(configuration, source);
    CVPixelBufferRef pixelBuffer = NULL;
    CMVideoFormatDescriptionRef description = NULL;
    CMSampleBufferRef sample = NULL;
    CMSampleTimingInfo timing;
    CFArrayRef attachments;
    CFMutableDictionaryRef attachment;
    CFNumberRef number;
    double frameRate = 30;
    int64_t durationNs;
    int64_t ptsNs = (int64_t) displayTime;

    if (CGRectIsEmpty(source) || surface == NULL || outputSize.width <= 0 || outputSize.height <= 0)
        return NULL;
    if (IOSurfaceGetWidth(surface) < (size_t) outputSize.width ||
        IOSurfaceGetHeight(surface) < (size_t) outputSize.height)
        return NULL;
    if (CVPixelBufferCreate(NULL, (size_t) outputSize.width, (size_t) outputSize.height,
            configuration.pixelFormat,
            /* A screen sample is backed by an IOSurface, which consumers draw from. */
            (CFDictionaryRef) @{ (id) kCVPixelBufferIOSurfacePropertiesKey : @{} },
            &pixelBuffer) != kCVReturnSuccess)
        return NULL;
    if (CVPixelBufferLockBaseAddress(pixelBuffer, 0) != kCVReturnSuccess) {
        CVPixelBufferRelease(pixelBuffer);
        return NULL;
    }
    if (IOSurfaceLock(surface, kIOSurfaceLockReadOnly, NULL) != 0) {
        CVPixelBufferUnlockBaseAddress(pixelBuffer, 0);
        CVPixelBufferRelease(pixelBuffer);
        return NULL;
    }
    {
        const uint8_t *from = (const uint8_t *) IOSurfaceGetBaseAddress(surface);
        uint8_t *to = (uint8_t *) CVPixelBufferGetBaseAddress(pixelBuffer);
        size_t fromStride = IOSurfaceGetBytesPerRow(surface);
        size_t toStride = CVPixelBufferGetBytesPerRow(pixelBuffer);
        size_t rowBytes = (size_t) outputSize.width * 4;
        size_t rows = (size_t) outputSize.height;

        if (rowBytes > toStride)
            rowBytes = toStride;
        for (size_t y = 0; y < rows; y++)
            memcpy(to + y * toStride, from + y * fromStride, rowBytes);
    }
    IOSurfaceUnlock(surface, kIOSurfaceLockReadOnly, NULL);
    CVPixelBufferUnlockBaseAddress(pixelBuffer, 0);

    if (CMVideoFormatDescriptionCreateForImageBuffer(NULL, pixelBuffer, &description) != noErr) {
        CVPixelBufferRelease(pixelBuffer);
        return NULL;
    }

    memset(&timing, 0, sizeof(timing));
    timing.presentationTimeStamp = ptsNs >= 0
        ? CMTimeMake(ptsNs, 1000000000)
        : CMTimeConvertScale(CMClockGetTime(CMClockGetHostTimeClock()), 1000000000,
            kCMTimeRoundingMethod_RoundHalfAwayFromZero);
    if (CMTimeGetSeconds(configuration.minimumFrameInterval) > 0)
        frameRate = 1 / CMTimeGetSeconds(configuration.minimumFrameInterval);
    durationNs = (int64_t) (1000000000 / frameRate);
    if (durationNs <= 0)
        durationNs = 33333333;
    timing.duration = CMTimeMake(durationNs, 1000000000);

    if (CMSampleBufferCreateReadyWithImageBuffer(NULL, pixelBuffer, description, &timing, &sample)
            != noErr) {
        CFRelease(description);
        CVPixelBufferRelease(pixelBuffer);
        return NULL;
    }
    CFRelease(description);
    CVPixelBufferRelease(pixelBuffer);

    attachments = CMSampleBufferGetSampleAttachmentsArray(sample, true);
    if (attachments != NULL && CFArrayGetCount(attachments) > 0) {
        attachment = (CFMutableDictionaryRef) CFArrayGetValueAtIndex(attachments, 0);
        number = CFNumberCreate(NULL, kCFNumberSInt64Type, &ptsNs);
        CFDictionarySetValue(attachment, (CFStringRef) SCStreamFrameInfoDisplayTime, number);
        CFRelease(number);

        {
            int64_t status = SCFrameStatusComplete;
            number = CFNumberCreate(NULL, kCFNumberSInt64Type, &status);
            CFDictionarySetValue(attachment, (CFStringRef) SCStreamFrameInfoStatus, number);
            CFRelease(number);
        }

        {
            int64_t one = 1;
            CFNumberRef scale = CFNumberCreate(NULL, kCFNumberSInt64Type, &one);
            CFDictionarySetValue(attachment, (CFStringRef) SCStreamFrameInfoScaleFactor, scale);
            CFDictionarySetValue(attachment, (CFStringRef) SCStreamFrameInfoContentScale, scale);
            CFRelease(scale);
        }
        /* The content, bounding and dirty rectangles lie in the frame, the screen rectangle on the
         * screen. With a scale factor of 1 the points of the frame are its pixels. */
        /* QUIRK: the dirty rectangles are dictionaries like the other rectangles, and the bounding rectangle lies
         * in the frame. Apple documents neither. Evidence: WebRTC's ScreenCaptureKit capturer reads them so
         * (webrtc.googlesource.com/src, modules/desktop_capture/mac/screen_capturer_sck.mm), inference tier.
         * Test: screencapturekit_frame_rectangles. */
        CGRect content = SCContentRect(configuration, source);
        size_t dirtyCount = 0;
        const CGRect *dirty = CGDisplayStreamUpdateGetRects(update, kCGDisplayStreamUpdateDirtyRects, &dirtyCount);
        NSMutableArray *dirtyRects = [NSMutableArray array];

        SCSetRectAttachment(attachment, SCStreamFrameInfoContentRect, content);
        SCSetRectAttachment(attachment, SCStreamFrameInfoBoundingRect, content);
        SCSetRectAttachment(attachment, SCStreamFrameInfoScreenRect, source);
        for (size_t i = 0; i < dirtyCount; i++)
            [dirtyRects addObject: [(id) CGRectCreateDictionaryRepresentation(dirty[i]) autorelease]];
        CFDictionarySetValue(attachment, (CFStringRef) SCStreamFrameInfoDirtyRects, dirtyRects);
    }
    return sample;
}

/* Calls the output, unless the display stream of the sample was stopped. */
static void SCCallOutput(SCStream *stream, CGDisplayStreamRef displayStream, DarlingScreenCaptureOutput *entry,
                         CMSampleBufferRef sample)
{
    @synchronized (stream) {
        if (stream->_displayStream != displayStream)
            return;
        dispatch_group_enter(stream->_callbacks);
    }
    [entry.output stream: stream didOutputSampleBuffer: sample ofType: SCStreamOutputTypeScreen];
    dispatch_group_leave(stream->_callbacks);
}

static void SCDeliverScreenSample(SCStream *stream, CGDisplayStreamRef displayStream, CMSampleBufferRef sample)
{
    NSArray *outputs;

    @synchronized (stream->_outputs) {
        outputs = [stream->_outputs copy];
    }
    for (DarlingScreenCaptureOutput *entry in outputs) {
        if (entry.type != SCStreamOutputTypeScreen)
            continue;
        if (![entry.output respondsToSelector:
                @selector(stream:didOutputSampleBuffer:ofType:)])
            continue;
        if (entry.queue != NULL) {
            CFRetain(sample);
            CFRetain(displayStream);
            [entry retain];
            [stream retain];
            dispatch_async(entry.queue, ^{
                SCCallOutput(stream, displayStream, entry, sample);
                CFRelease(displayStream);
                CFRelease(sample);
                [entry release];
                [stream release];
            });
        } else {
            SCCallOutput(stream, displayStream, entry, sample);
        }
    }
    [outputs release];
}

static void SCDisplayStreamFrame(SCStream *stream, CGDisplayStreamRef displayStream, SCContentFilter *filter,
                                 SCStreamConfiguration *configuration, IOSurfaceRef surface, uint64_t displayTime,
                                 CGDisplayStreamUpdateRef update)
{
    CGRect displayBounds = CGRectZero;
    CGRect source;
    CMSampleBufferRef sample;

    if (__atomic_load_n(&stream->_displayStream, __ATOMIC_ACQUIRE) != displayStream)
        return;
    source = SCSourceRect(filter, configuration, &displayBounds, NULL);
    sample = SCCreateScreenSampleBuffer(configuration, surface, displayTime, update, source);
    if (sample == NULL)
        return;
    SCDeliverScreenSample(stream, displayStream, sample);
    CFRelease(sample);
}

/* The display stream reports Stopped once, when we stop it or when the
 * backend ends it. Only the second case is an error for the client. The
 * report of a display stream that we stopped can come after the next one
 * started. */
static void SCDisplayStreamStopped(SCStream *stream, CGDisplayStreamRef displayStream)
{
    CGDisplayStreamRef current = displayStream;
    NSError *nsError;

    if (!__atomic_compare_exchange_n(&stream->_displayStream, &current, NULL, false,
            __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE))
        return;
    __atomic_store_n(&stream->_capturing, NO, __ATOMIC_RELEASE);
    CFRelease(displayStream);
    SCSetStreamedWindow(stream, nil);
    nsError = SCMakeError(SCStreamErrorSystemStoppedStream,
        @"The display stream was stopped by the system.");
    [stream retain];
    dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
        id<SCStreamDelegate> delegate = stream->_delegate;
        if (delegate != nil && [delegate respondsToSelector: @selector(stream:didStopWithError:)])
            [delegate stream: stream didStopWithError: nsError];
        [stream release];
    });
}

@implementation SCStream

- (instancetype)initWithFilter:(SCContentFilter *)contentFilter
                 configuration:(SCStreamConfiguration *)streamConfig
                      delegate:(id<SCStreamDelegate>)delegate
{
    self = [super init];
    if (self == nil || contentFilter == nil || streamConfig == nil)
        return nil;

    _filter = [contentFilter copy];
    _configuration = [streamConfig copy];
    _delegate = delegate;
    _outputs = [[NSMutableArray alloc] init];
    _startQueue = dispatch_queue_create("com.apple.ScreenCaptureKit.stream", DISPATCH_QUEUE_SERIAL);
    _callbacks = dispatch_group_create();
    return self;
}

- (void)dealloc
{
    [self stopCaptureSynchronously];
    [_filter release];
    [_configuration release];
    [_outputs release];
    if (_startQueue != NULL)
        dispatch_release(_startQueue);
    if (_callbacks != NULL)
        dispatch_release(_callbacks);
    [super dealloc];
}

- (BOOL)isCapturing
{
    return __atomic_load_n(&_capturing, __ATOMIC_ACQUIRE);
}

- (CMClockRef)synchronizationClock
{
    return CMClockGetHostTimeClock();
}

- (BOOL)addStreamOutput:(id<SCStreamOutput>)output
                   type:(SCStreamOutputType)type
       sampleHandlerQueue:(dispatch_queue_t)sampleHandlerQueue
                   error:(NSError **)error
{
    DarlingScreenCaptureOutput *entry;

    if (output == nil) {
        if (error != NULL)
            *error = SCMakeError(SCStreamErrorFailedToStart, @"A stream output is required.");
        return NO;
    }
    /* An audio output is accepted, so that a client which records sound next to
     * the screen keeps its picture, but no audio samples are delivered to it:
     * no system audio is captured. */
    if (type != SCStreamOutputTypeScreen && type != SCStreamOutputTypeAudio) {
        if (error != NULL)
            *error = type == SCStreamOutputTypeMicrophone
                ? SCMakeError(SCStreamErrorFailedToStartMicrophoneCapture,
                    @"Microphone stream outputs are not supported by this backend.")
                : SCMakeError(SCStreamErrorInvalidParameter, @"Unknown stream output type.");
        return NO;
    }

    entry = [[[DarlingScreenCaptureOutput alloc] init] autorelease];
    entry.output = output;
    entry.type = type;
    if (sampleHandlerQueue != NULL) {
        dispatch_retain(sampleHandlerQueue);
        entry.queue = sampleHandlerQueue;
    }

    @synchronized (_outputs) {
        for (DarlingScreenCaptureOutput *existing in _outputs) {
            if (existing.output == output && existing.type == type) {
                if (error != NULL)
                    *error = SCMakeError(SCStreamErrorFailedToStart,
                        @"The stream output is already registered.");
                return NO;
            }
        }
        [_outputs addObject: entry];
    }
    return YES;
}

- (BOOL)removeStreamOutput:(id<SCStreamOutput>)output
                      type:(SCStreamOutputType)type
                     error:(NSError **)error
{
    BOOL removed = NO;

    @synchronized (_outputs) {
        for (DarlingScreenCaptureOutput *entry in [[_outputs copy] autorelease]) {
            if (entry.output == output && entry.type == type) {
                [_outputs removeObject: entry];
                removed = YES;
                break;
            }
        }
    }
    if (!removed && error != NULL)
        *error = SCMakeError(SCStreamErrorFailedToStart, @"The stream output is not registered.");
    return removed;
}

- (BOOL)addRecordingOutput:(SCRecordingOutput *)recordingOutput error:(NSError **)error
{
    (void) recordingOutput;
    if (error != NULL)
        *error = SCMakeError(SCStreamErrorFailedToStart,
            @"Recording outputs are not supported by this backend.");
    return NO;
}

- (BOOL)removeRecordingOutput:(SCRecordingOutput *)recordingOutput error:(NSError **)error
{
    (void) recordingOutput;
    if (error != NULL)
        *error = SCMakeError(SCStreamErrorFailedToStart,
            @"Recording outputs are not supported by this backend.");
    return NO;
}

/* Makes a change to the configuration or the filter. A running capture starts again with it. */
- (void)updateWithBlock:(void (^)(void))change completionHandler:(void (^)(NSError *))completionHandler
{
    [self retain];
    dispatch_async(_startQueue, ^{
        NSError *error = nil;
        unsigned stops = 0;
        BOOL running;

        @synchronized (self) {
            running = _displayStream != NULL;
            if (running)
                stops = [self announceStart];
        }
        [self stopCaptureSynchronously];
        change();
        if (running)
            error = [self startCaptureSynchronously: stops];
        SCDispatchErrorCompletion(completionHandler, error);
        [self release];
    });
}

- (void)updateConfiguration:(SCStreamConfiguration *)streamConfig
          completionHandler:(void (^)(NSError *))completionHandler
{
    if (streamConfig == nil) {
        SCDispatchErrorCompletion(completionHandler,
            SCMakeError(SCStreamErrorFailedToStart, @"A stream configuration is required."));
        return;
    }

    SCStreamConfiguration *copy = [streamConfig copy];
    [self updateWithBlock: ^{
        [_configuration release];
        _configuration = copy;
    } completionHandler: completionHandler];
}

- (void)updateContentFilter:(SCContentFilter *)contentFilter
          completionHandler:(void (^)(NSError *))completionHandler
{
    if (contentFilter == nil) {
        SCDispatchErrorCompletion(completionHandler,
            SCMakeError(SCStreamErrorFailedToStart, @"A content filter is required."));
        return;
    }

    SCContentFilter *copy = [contentFilter copy];
    [self updateWithBlock: ^{
        [_filter release];
        _filter = copy;
    } completionHandler: completionHandler];
}

- (void)startCaptureWithCompletionHandler:(void (^)(NSError *))completionHandler
{
    unsigned stops = [self announceStart];

    [self retain];
    dispatch_async(_startQueue, ^{
        NSError *error = [self startCaptureSynchronously: stops];
        SCDispatchErrorCompletion(completionHandler, error);
        [self release];
    });
}

- (void)stopCaptureWithCompletionHandler:(void (^)(NSError *))completionHandler
{
    CGDisplayStreamRef displayStream;
    BOOL running;

    @synchronized (self) {
        running = _pendingStarts > 0 || _displayStream != NULL;
        _pendingStarts = 0;
        _stops++;
        displayStream = [self takeDisplayStream];
    }
    [self retain];
    dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
        if (displayStream != NULL) {
            CGDisplayStreamStop(displayStream);
            CFRelease(displayStream);
        }
        dispatch_group_notify(_callbacks, dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
            SCDispatchErrorCompletion(completionHandler, running ? nil :
                SCMakeError(SCStreamErrorAttemptToStopStreamState, @"The stream is not running."));
            [self release];
        });
    });
}

- (unsigned)announceStart
{
    @synchronized (self) {
        _pendingStarts++;
        return _stops;
    }
}

/* Starts the capture, unless a stop came since the start was announced. */
- (NSError *)startCaptureSynchronously:(unsigned)stops
{
    NSError *error = [self startDisplayStream: stops];

    @synchronized (self) {
        if (_stops == stops)
            _pendingStarts--;
    }
    return error;
}

- (NSError *)startDisplayStream:(unsigned)stops
{
    CGRect bounds = CGRectZero;
    CGRect source;
    CGDirectDisplayID displayID = CGMainDisplayID();
    CGSize outputSize;
    __block CGDisplayStreamRef displayStream;
    NSMutableDictionary *properties;
    dispatch_queue_t queue;
    CGError status;
    BOOL stopped;

    if (__atomic_load_n(&_capturing, __ATOMIC_ACQUIRE))
        return nil;
    if (_filter->_unsupportedFilter)
        return SCMakeError(SCStreamErrorFailedToStart,
            @"This content filter cannot be enforced by the display stream.");
    if (!SCPixelFormatIsSupported(_configuration.pixelFormat))
        return SCMakeError(SCStreamErrorFailedToStart,
            @"The requested pixel format is not supported by this backend.");

    source = SCSourceRect(_filter, _configuration, &bounds, &displayID);
    if (CGRectIsEmpty(CGDisplayBounds(displayID)))
        return SCMakeError(SCStreamErrorFailedToStart, @"The requested display is not available.");
    if (CGRectIsEmpty(bounds) || CGRectIsEmpty(source))
        return SCMakeError(SCStreamErrorFailedToStart, @"The requested content is not on a display.");
    outputSize = SCOutputSize(_configuration, source);
    if (outputSize.width < 1 || outputSize.height < 1)
        return SCMakeError(SCStreamErrorInvalidParameter, @"The output size is empty.");

    properties = [NSMutableDictionary dictionary];
    if (_filter->_targetWindow != nil) {
        [properties setObject: [NSNumber numberWithUnsignedInt: _filter->_targetWindow.windowID]
                       forKey: (id) _kCGSDisplayStreamWindow];
    } else {
        /* An excepted window is shown when its application is left out, and left out otherwise: an
         * excluded window is an exception where no application is excluded. */
        if ([_filter->_filterExcludedApplications count] > 0)
            [properties setObject: [_filter->_filterExcludedApplications valueForKey: @"processID"]
                           forKey: (id) _kCGSDisplayStreamExcludedProcesses];
        if ([_filter->_filterExcludedWindows count] > 0)
            [properties setObject: [_filter->_filterExcludedWindows valueForKey: @"windowID"]
                           forKey: (id) _kCGSDisplayStreamExceptedWindows];
    }
    if (_filter->_targetWindow == nil || !CGRectIsEmpty(_configuration.sourceRect)) {
        CFDictionaryRef dictionary = CGRectCreateDictionaryRepresentation(
            _filter->_targetWindow != nil ? _configuration.sourceRect : source);
        [properties setObject: (id) dictionary forKey: (id) kCGDisplayStreamSourceRect];
        CFRelease(dictionary);
    }
    if (!CGRectIsEmpty(_configuration.destinationRect)) {
        CFDictionaryRef dictionary = CGRectCreateDictionaryRepresentation(_configuration.destinationRect);
        [properties setObject: (id) dictionary forKey: (id) kCGDisplayStreamDestinationRect];
        CFRelease(dictionary);
    }
    [properties setObject: [NSNumber numberWithBool: _configuration.preservesAspectRatio]
                   forKey: (id) kCGDisplayStreamPreserveAspectRatio];
    [properties setObject: [NSNumber numberWithBool: _configuration.showsCursor]
                   forKey: (id) kCGDisplayStreamShowCursor];
    if (CMTimeGetSeconds(_configuration.minimumFrameInterval) > 0)
        [properties setObject: [NSNumber numberWithDouble: CMTimeGetSeconds(_configuration.minimumFrameInterval)]
                       forKey: (id) kCGDisplayStreamMinimumFrameTime];
    if (_configuration.queueDepth > 0)
        [properties setObject: [NSNumber numberWithInteger: _configuration.queueDepth]
                       forKey: (id) kCGDisplayStreamQueueDepth];

    queue = dispatch_queue_create("com.apple.ScreenCaptureKit.display-stream", DISPATCH_QUEUE_SERIAL);
    /* The handler holds the stream until the display stream reports Stopped,
     * so a stream must be stopped before it is released. It keeps the filter and the configuration of this
     * start, because an update can replace them while it makes a frame. */
    SCContentFilter *filter = _filter;
    SCStreamConfiguration *configuration = _configuration;
    displayStream = CGDisplayStreamCreateWithDispatchQueue(displayID,
        (size_t) outputSize.width, (size_t) outputSize.height, _configuration.pixelFormat,
        (CFDictionaryRef) properties, queue,
        ^(CGDisplayStreamFrameStatus status, uint64_t displayTime, IOSurfaceRef surface,
          CGDisplayStreamUpdateRef update) {
            if (status == kCGDisplayStreamFrameStatusStopped)
                SCDisplayStreamStopped(self, displayStream);
            else if (status == kCGDisplayStreamFrameStatusFrameComplete)
                SCDisplayStreamFrame(self, displayStream, filter, configuration, surface, displayTime, update);
        });
    dispatch_release(queue);
    if (displayStream == NULL)
        return SCMakeError(SCStreamErrorFailedToStart, @"The display stream could not be created.");

    /* The start may wait for the user. A stop meanwhile only takes _displayStream away. */
    CFRetain(displayStream);
    @synchronized (self) {
        if (_stops != stops) {
            CFRelease(displayStream);
            CFRelease(displayStream);
            return SCStoppedError();
        }
        _startingStream = displayStream;
        __atomic_store_n(&_displayStream, displayStream, __ATOMIC_RELEASE);
        __atomic_store_n(&_capturing, YES, __ATOMIC_RELEASE);
        SCSetStreamedWindow(self, _filter->_targetWindow);
    }
    status = CGDisplayStreamStart(displayStream);
    @synchronized (self) {
        if (_startingStream == displayStream)
            _startingStream = NULL;
        stopped = __atomic_load_n(&_displayStream, __ATOMIC_ACQUIRE) != displayStream;
        if (!stopped && status != kCGErrorSuccess)
            [self stopCaptureSynchronously];
    }
    if (stopped)
        CGDisplayStreamStop(displayStream);
    CFRelease(displayStream);
    if (stopped)
        return SCStoppedError();
    if (status != kCGErrorSuccess) {
        /* When the user says no (or without any capture service) the client sees
         * the error for a denied screen recording request. */
        return status == kCGErrorCannotComplete ? SCDeniedError() : SCMakeError(SCStreamErrorFailedToStart,
            @"The display stream could not be started.");
    }
    return nil;
}

/* Takes the display stream away from the stream, which gives no more pictures then. Returns it if the caller has to
 * stop it: one that is still starting is ended by the start. */
- (CGDisplayStreamRef)takeDisplayStream
{
    CGDisplayStreamRef displayStream;

    @synchronized (self) {
        displayStream = __atomic_exchange_n(&_displayStream, NULL, __ATOMIC_ACQ_REL);
        __atomic_store_n(&_capturing, NO, __ATOMIC_RELEASE);
        SCSetStreamedWindow(self, nil);
        if (displayStream != NULL && displayStream == _startingStream) {
            CFRelease(displayStream);
            displayStream = NULL;
        }
    }
    return displayStream;
}

- (void)stopCaptureSynchronously
{
    CGDisplayStreamRef displayStream = [self takeDisplayStream];

    if (displayStream != NULL) {
        CGDisplayStreamStop(displayStream);
        CFRelease(displayStream);
    }
}

- (BOOL)restartCaptureWithError:(NSError **)error
{
    NSError *localError;

    [self stopCaptureSynchronously];
    localError = [self startCaptureSynchronously: [self announceStart]];
    if (error != NULL)
        *error = localError;
    return localError == nil;
}

@end

@implementation SCScreenshotConfiguration

@synthesize width = _width, height = _height, showsCursor = _showsCursor, sourceRect = _sourceRect,
    destinationRect = _destinationRect, ignoreShadows = _ignoreShadows, ignoreClipping = _ignoreClipping,
    includeChildWindows = _includeChildWindows, displayIntent = _displayIntent,
    dynamicRange = _dynamicRange, contentType = _contentType, fileURL = _fileURL;

- (void)dealloc
{
    [_contentType release];
    [_fileURL release];
    [super dealloc];
}

@end

@implementation SCScreenshotOutput
@synthesize sdrImage = _sdrImage, hdrImage = _hdrImage, fileURL = _fileURL;
@end

/* Keeps the first frame of a stream, or the error that ended the stream before it. */
@interface DarlingScreenshotOutput : NSObject <SCStreamOutput, SCStreamDelegate> {
@public
    dispatch_semaphore_t _done;
    CMSampleBufferRef _sample;
    NSError *_error;
}
@end

@implementation DarlingScreenshotOutput

- (instancetype)init
{
    self = [super init];
    if (self != nil)
        _done = dispatch_semaphore_create(0);
    return self;
}

- (void)dealloc
{
    dispatch_release(_done);
    if (_sample != NULL)
        CFRelease(_sample);
    [_error release];
    [super dealloc];
}

- (void)finishWithSample:(CMSampleBufferRef)sample error:(NSError *)error
{
    @synchronized (self) {
        if (_sample != NULL || _error != nil)
            return;
        if (sample != NULL)
            _sample = (CMSampleBufferRef) CFRetain(sample);
        _error = [error retain];
    }
    dispatch_semaphore_signal(_done);
}

- (void)stream:(SCStream *)stream didOutputSampleBuffer:(CMSampleBufferRef)sampleBuffer ofType:(SCStreamOutputType)type
{
    [self finishWithSample: sampleBuffer error: nil];
}

- (void)stream:(SCStream *)stream didStopWithError:(NSError *)error
{
    [self finishWithSample: NULL error: error];
}

@end

/* The first frame of a stream with the filter and the configuration. The caller releases it. */
static CMSampleBufferRef SCCopyScreenshotSample(SCContentFilter *filter, SCStreamConfiguration *configuration,
                                                NSError **error)
{
    DarlingScreenshotOutput *output = [[[DarlingScreenshotOutput alloc] init] autorelease];
    SCStream *stream;

    if (filter == nil || configuration == nil) {
        *error = SCMakeError(SCStreamErrorInvalidParameter, @"A content filter and a configuration are required.");
        return NULL;
    }
    stream = [[[SCStream alloc] initWithFilter: filter configuration: configuration delegate: output] autorelease];
    [stream addStreamOutput: output type: SCStreamOutputTypeScreen sampleHandlerQueue: NULL error: NULL];
    *error = [stream startCaptureSynchronously: [stream announceStart]];
    if (*error != nil)
        return NULL;
    /* A source that is running delivers its first frame at once; one that never does must not leave the
     * client waiting. */
    dispatch_semaphore_wait(output->_done, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC));
    [stream stopCaptureSynchronously];
    [output finishWithSample: NULL error: SCMakeError(SCStreamErrorNoCaptureSource, @"The stream delivered no frame.")];
    *error = [[output->_error retain] autorelease];
    return output->_sample != NULL ? (CMSampleBufferRef) CFRetain(output->_sample) : NULL;
}

static void SCCaptureScreenshot(SCContentFilter *filter, SCStreamConfiguration *configuration,
                                void (^handler)(CMSampleBufferRef, NSError *))
{
    filter = [[filter copy] autorelease];
    configuration = [[configuration copy] autorelease];
    dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
        @autoreleasepool {
            NSError *error = nil;
            CMSampleBufferRef sample = SCCopyScreenshotSample(filter, configuration, &error);

            handler(sample, error);
            if (sample != NULL)
                CFRelease(sample);
        }
    });
}

static void SCReleaseImagePixels(void *info, const void *data, size_t size)
{
    CVPixelBufferUnlockBaseAddress((CVPixelBufferRef) info, kCVPixelBufferLock_ReadOnly);
    CVPixelBufferRelease((CVPixelBufferRef) info);
}

/* An image that keeps the pixel buffer and shows its pixels, which are in the color space of the display. */
static CGImageRef SCCreateImage(CVPixelBufferRef pixels)
{
    size_t height = CVPixelBufferGetHeight(pixels), rowBytes = CVPixelBufferGetBytesPerRow(pixels);
    OSType format = CVPixelBufferGetPixelFormatType(pixels);
    CGBitmapInfo info = (CGBitmapInfo) (format == kCVPixelFormatType_32BGRA || format == kCVPixelFormatType_32ARGB
        ? kCGImageAlphaPremultipliedFirst : kCGImageAlphaPremultipliedLast);
    CGDataProviderRef provider;
    CGColorSpaceRef space;
    CGImageRef image;

    info |= format == kCVPixelFormatType_32BGRA || format == kCVPixelFormatType_32ABGR
        ? kCGBitmapByteOrder32Little : kCGBitmapByteOrder32Big;
    if (CVPixelBufferLockBaseAddress(pixels, kCVPixelBufferLock_ReadOnly) != kCVReturnSuccess)
        return NULL;
    provider = CGDataProviderCreateWithData(CVPixelBufferRetain(pixels), CVPixelBufferGetBaseAddress(pixels),
        rowBytes * height, SCReleaseImagePixels);
    space = CGColorSpaceCreateDeviceRGB();
    image = CGImageCreate(CVPixelBufferGetWidth(pixels), height, 8, 32, rowBytes, space, info, provider, NULL, false,
        kCGRenderingIntentDefault);
    CGColorSpaceRelease(space);
    CGDataProviderRelease(provider);
    return image;
}

@implementation SCScreenshotManager

+ (void)captureImageWithFilter:(SCContentFilter *)contentFilter
                 configuration:(SCStreamConfiguration *)config
             completionHandler:(void (^)(CGImageRef, NSError *))completionHandler
{
    if (completionHandler == nil)
        return;
    /* CoreGraphics reads no image with 10 bits per component. The pixels of the screen have 8, so nothing is lost. */
    if (config.pixelFormat == kCVPixelFormatType_ARGB2101010LEPacked) {
        config = [[config copy] autorelease];
        config.pixelFormat = kCVPixelFormatType_32BGRA;
    }
    SCCaptureScreenshot(contentFilter, config, ^(CMSampleBufferRef sample, NSError *error) {
        CGImageRef image = sample != NULL ? SCCreateImage(CMSampleBufferGetImageBuffer(sample)) : NULL;

        if (image == NULL && error == nil)
            error = SCMakeError(SCStreamErrorInternalError, @"The image could not be created.");
        completionHandler(image, error);
        CGImageRelease(image);
    });
}

+ (void)captureSampleBufferWithFilter:(SCContentFilter *)contentFilter
                        configuration:(SCStreamConfiguration *)config
                    completionHandler:(void (^)(CMSampleBufferRef, NSError *))completionHandler
{
    if (completionHandler != nil)
        SCCaptureScreenshot(contentFilter, config, completionHandler);
}

+ (void)captureImageInRect:(CGRect)rect completionHandler:(void (^)(CGImageRef, NSError *))completionHandler
{
    (void) rect;
    SCDispatchScreenshotErrorCompletion((void (^)(id, NSError *)) completionHandler,
        SCUnavailableError());
}

+ (void)captureScreenshotWithFilter:(SCContentFilter *)contentFilter
                      configuration:(SCScreenshotConfiguration *)config
                  completionHandler:(void (^)(id, NSError *))completionHandler
{
    (void) contentFilter;
    (void) config;
    SCDispatchScreenshotErrorCompletion(completionHandler, SCUnavailableError());
}

+ (void)captureScreenshotWithRect:(CGRect)rect
                    configuration:(SCScreenshotConfiguration *)config
                completionHandler:(void (^)(id, NSError *))completionHandler
{
    (void) rect;
    (void) config;
    SCDispatchScreenshotErrorCompletion(completionHandler, SCUnavailableError());
}

@end

@implementation SCContentSharingPickerConfiguration

@synthesize allowedPickerModes = _allowedPickerModes, excludedWindowIDs = _excludedWindowIDs,
    excludedBundleIDs = _excludedBundleIDs, allowsChangingSelectedContent = _allowsChangingSelectedContent;

- (instancetype)init
{
    self = [super init];
    if (self != nil)
    {
        // QUIRK: a new configuration allows every picker mode and a new picker reports a stream limit of 1, although
        // both properties are optional in the header. Not documented. Evidence: black-box observation on macOS 26.7.3
        // (tier 2, probe sck of round r12b). Test: screencapturekit_content_sharing_picker (test_quirk_defaults)
        _allowedPickerModes = SCContentSharingPickerModeSingleWindow | SCContentSharingPickerModeMultipleWindows |
            SCContentSharingPickerModeSingleApplication | SCContentSharingPickerModeMultipleApplications |
            SCContentSharingPickerModeSingleDisplay;
        _excludedWindowIDs = @[];
        _excludedBundleIDs = @[];
        _allowsChangingSelectedContent = YES;
    }
    return self;
}

- (void)dealloc
{
    [_excludedWindowIDs release];
    [_excludedBundleIDs release];
    [super dealloc];
}

- (void)setExcludedWindowIDs:(NSArray<NSNumber *> *)ids
{
    if (ids != _excludedWindowIDs)
    {
        [_excludedWindowIDs release];
        _excludedWindowIDs = [ids copy];
    }
}

- (void)setExcludedBundleIDs:(NSArray<NSString *> *)ids
{
    if (ids != _excludedBundleIDs)
    {
        [_excludedBundleIDs release];
        _excludedBundleIDs = [ids copy];
    }
}

- (id)copyWithZone:(NSZone *)zone
{
    SCContentSharingPickerConfiguration *copy = [[[self class] allocWithZone: zone] init];

    if (copy == nil)
        return nil;
    copy.allowedPickerModes = _allowedPickerModes;
    copy.excludedWindowIDs = _excludedWindowIDs;
    copy.excludedBundleIDs = _excludedBundleIDs;
    copy.allowsChangingSelectedContent = _allowsChangingSelectedContent;
    return copy;
}

@end

@interface SCContentSharingPicker () {
    NSHashTable *_observers;
}
@end

@implementation SCContentSharingPicker

@synthesize defaultConfiguration = _defaultConfiguration, maximumStreamCount = _maximumStreamCount,
    active = _active;

+ (SCContentSharingPicker *)sharedPicker
{
    static SCContentSharingPicker *shared;
    static dispatch_once_t once;

    dispatch_once(&once, ^{
        shared = [[SCContentSharingPicker alloc] init];
    });
    return shared;
}

- (instancetype)init
{
    self = [super init];
    if (self != nil)
    {
        _observers = [[NSHashTable weakObjectsHashTable] retain];
        _defaultConfiguration = [[SCContentSharingPickerConfiguration alloc] init];
        _maximumStreamCount = [@1 retain];
    }
    return self;
}

- (void)dealloc
{
    [_observers release];
    [_defaultConfiguration release];
    [_maximumStreamCount release];
    [super dealloc];
}

- (void)setDefaultConfiguration:(SCContentSharingPickerConfiguration *)configuration
{
    if (configuration != _defaultConfiguration)
    {
        [_defaultConfiguration release];
        _defaultConfiguration = [configuration copy];
    }
}

- (void)setMaximumStreamCount:(NSNumber *)count
{
    if (count != _maximumStreamCount)
    {
        [_maximumStreamCount release];
        _maximumStreamCount = [count copy];
    }
}

- (void)addObserver:(id<SCContentSharingPickerObserver>)observer
{
    @synchronized (self)
    {
        [_observers addObject: observer];
    }
}

- (void)removeObserver:(id<SCContentSharingPickerObserver>)observer
{
    @synchronized (self)
    {
        [_observers removeObject: observer];
    }
}

- (void)setConfiguration:(SCContentSharingPickerConfiguration *)pickerConfig forStream:(SCStream *)stream
{
    // Apple's API has no getter for per-stream configurations and Darling shows no picker to apply one to.
    (void) pickerConfig;
    (void) stream;
}

// Darling has no system picker UI, so the user can never choose content. Presenting reports a
// cancelled selection, which every observer must already handle and which leaves the app's current
// capture (if any) untouched; reporting a failed start or an updated filter would claim something
// happened. Delivery is asynchronous on the main queue, as a real picker's callbacks are, so an
// app that presents from inside its own observer is not re-entered.
- (void)darlingCancelForStream:(SCStream *)stream
{
    NSArray *observers;

    @synchronized (self)
    {
        // The documentation says the picker does not appear while it is not active. What the real
        // picker reports to observers in that case is not documented, so nothing is reported.
        if (!_active)
            return;
        observers = [_observers allObjects];
    }
    dispatch_async(dispatch_get_main_queue(), ^{
        for (id<SCContentSharingPickerObserver> observer in observers)
        {
            BOOL stillObserving;

            @synchronized (self)
            {
                stillObserving = [_observers containsObject: observer];
            }
            if (stillObserving)
                [observer contentSharingPicker: self didCancelForStream: stream];
        }
    });
}

- (void)present
{
    [self darlingCancelForStream: nil];
}

- (void)presentPickerUsingContentStyle:(SCShareableContentStyle)contentStyle
{
    (void) contentStyle;
    [self darlingCancelForStream: nil];
}

- (void)presentPickerForStream:(SCStream *)stream
{
    [self darlingCancelForStream: stream];
}

- (void)presentPickerForStream:(SCStream *)stream usingContentStyle:(SCShareableContentStyle)contentStyle
{
    (void) contentStyle;
    [self darlingCancelForStream: stream];
}

@end
