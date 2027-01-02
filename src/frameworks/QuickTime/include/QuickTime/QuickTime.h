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


#ifndef _QuickTime_H_
#define _QuickTime_H_

#include <MacTypes.h>
#include <QuickTime/ImageCompression.h>
#if !__LP64__
#include <CoreServices/CoreServices.h>
#include <Carbon/Carbon.h>
#include <QD/QD.h>
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* Movie Toolbox functions implemented by Darling. Movies are in-memory
 * objects of one process-wide, non-reentrant environment. Apple declares the
 * long parameters and results below as 32 bits on i386; SInt32 keeps that
 * width on x86_64. */
typedef struct MovieType **Movie;

/* newMovieFlags. Movies never resolve external data references and have no
 * alternate tracks to select, so all but newMovieActive change nothing. */
enum {
    newMovieActive = 1 << 0,
    newMovieDontResolveDataRefs = 1 << 1,
    newMovieDontAskUnresolvedDataRefs = 1 << 2,
    newMovieDontAutoAlternates = 1 << 3
};

/* LoadMovieIntoRam flags. */
enum {
    keepInRam = 1 << 0,
    unkeepInRam = 1 << 1,
    flushFromRam = 1 << 2,
    loadForwardTrackEdits = 1 << 3,
    loadBackwardTrackEdits = 1 << 4
};

#if !__LP64__
typedef struct PointerDataRefRecord {
    void *data;
    Size dataLength;
} PointerDataRefRecord;

typedef PointerDataRefRecord *PointerDataRefPtr;

enum { movieInDataForkResID = -1 };

OSErr NewMovieFromFile(Movie *theMovie, short resRefNum,
                      short *resId, Str255 resName,
                      short newMovieFlags,
                      Boolean *dataRefWasChanged);

enum { PointerDataHandlerSubType = 0x70747220 };

typedef struct TrackType **Track;
typedef struct MediaType **Media;

SInt32 GetMovieTrackCount(Movie movie);
Track GetMovieIndTrack(Movie movie, SInt32 index);
Media GetTrackMedia(Track track);
TimeScale GetMediaTimeScale(Media media);
SInt32 GetMediaSampleCount(Media media);

/* Media time is expressed in the media's own time scale. */
TimeValue GetMediaDuration(Media media);

void SampleNumToMediaTime(Media media, long logicalSampleNum,
                          TimeValue *sampleTime,
                          TimeValue *sampleDuration);

void MediaTimeToSampleNum(Media media, TimeValue time,
                          long *sampleNum,
                          TimeValue *sampleTime,
                          TimeValue *sampleDuration);

enum {
    nextTimeMediaSample = 1,
    nextTimeMediaEdit = 2,
    nextTimeTrackEdit = 4,
    nextTimeSyncSample = 8,
    nextTimeEdgeOK = 0x4000,
    nextTimeIgnoreActiveSegment = 0x8000
};

void GetMediaNextInterestingTime(Media media,
                                 short interestingTimeFlags,
                                 TimeValue time, Fixed rate,
                                 TimeValue *interestingTime,
                                 TimeValue *interestingDuration);


#pragma pack(push, 2)
typedef struct SampleDescription {
    SInt32 descSize;
    OSType dataFormat;
    SInt32 resvd1;
    SInt16 resvd2;
    SInt16 dataRefIndex;
} SampleDescription;

typedef SampleDescription *SampleDescriptionPtr;
typedef SampleDescription **SampleDescriptionHandle;

typedef struct SoundDescription {
    SInt32 descSize;
    OSType dataFormat;
    SInt32 resvd1;
    SInt16 resvd2;
    SInt16 dataRefIndex;
    SInt16 version;
    SInt16 revlevel;
    SInt32 vendor;
    SInt16 numChannels;
    SInt16 sampleSize;
    SInt16 compressionID;
    SInt16 packetSize;
    UInt32 sampleRate;
} SoundDescription;

/* Version 1: how compressed packets relate to samples (QuickTime File Format, "Sound Sample Description (Version 1)") */
typedef struct SoundDescriptionV1 {
    SoundDescription desc;
    UInt32 samplesPerPacket;
    UInt32 bytesPerPacket;    /* of one channel */
    UInt32 bytesPerFrame;     /* a packet of each channel */
    UInt32 bytesPerSample;    /* uncompressed */
} SoundDescriptionV1;
typedef SoundDescriptionV1 *SoundDescriptionV1Ptr;
typedef SoundDescriptionV1Ptr *SoundDescriptionV1Handle;
#pragma pack(pop)

typedef SoundDescription *SoundDescriptionPtr;
typedef SoundDescription **SoundDescriptionHandle;

OSErr GetMediaSample(Media media, Handle dataOut,
                     SInt32 maxSizeToGrow, SInt32 *size,
                     TimeValue time, TimeValue *sampleTime,
                     TimeValue *durationPerSample,
                     SampleDescriptionHandle sampleDescriptionH,
                     SInt32 *sampleDescriptionIndex,
                     SInt32 maxNumberOfSamples,
                     SInt32 *numberOfSamples, SInt16 *sampleFlags);

void GetMediaSampleDescription(Media media, SInt32 index,
                               SampleDescriptionHandle descH);

SInt32 GetMediaSampleDescriptionCount(Media media);

/* Media types and characteristics, and GetMovieIndTrackType flags. */
enum {
    SoundMediaType = 0x736f756e,           /* 'soun' */
    VideoMediaType = 0x76696465,           /* 'vide' */
    AudioMediaCharacteristic = 0x65617273, /* 'ears' */
    VisualMediaCharacteristic = 0x65796573 /* 'eyes' */
};

enum {
    movieTrackMediaType = 1 << 0,
    movieTrackCharacteristic = 1 << 1,
    movieTrackEnabledOnly = 1 << 2
};

Track GetMovieIndTrackType(Movie theMovie, SInt32 index, OSType trackType,
                           SInt32 flags);

/* Reports the media type and the handler identity recorded in the movie. */
void GetMediaHandlerDescription(Media theMedia, OSType *mediaType,
                                Str255 creatorName,
                                OSType *creatorManufacturer);

/* Returns a new handle with the extension's contents, which the caller
 * disposes of. */
OSErr GetSoundDescriptionExtension(SoundDescriptionHandle desc,
                                   Handle *extension, OSType idType);

/* Creating and saving movies: single-fork files, sound tracks with
 * uncompressed 16-bit samples, media placed whole in its track. */
enum {
    MovieFileType = 0x4d6f6f56             /* 'MooV' */
};

enum {
    createMovieFileDeleteCurFile = -2147483647 - 1, /* 1 << 31 */
    createMovieFileDontCreateMovie = 1 << 30,
    createMovieFileDontOpenFile = 1 << 29,
    createMovieFileDontCreateResFile = 1 << 28
};

OSErr CreateMovieFile(const FSSpec *fileSpec, OSType creator,
                      ScriptCode scriptTag, SInt32 createMovieFileFlags,
                      short *resRefNum, Movie *newmovie);
void GetMovieBox(Movie movie, Rect *boxRect);
Track NewMovieTrack(Movie theMovie, Fixed width, Fixed height,
                    short trackVolume);
Media NewTrackMedia(Track theTrack, OSType mediaType, TimeScale timeScale,
                    Handle dataRef, OSType dataRefType);
OSErr BeginMediaEdits(Media theMedia);
OSErr EndMediaEdits(Media theMedia);
OSErr AddMediaSample(Media theMedia, Handle dataIn, SInt32 inOffset,
                     UInt32 size, TimeValue durationPerSample,
                     SampleDescriptionHandle sampleDescriptionH,
                     SInt32 numberOfSamples, short sampleFlags,
                     TimeValue *sampleTime);
OSErr InsertMediaIntoTrack(Track theTrack, TimeValue trackStart,
                           TimeValue mediaTime, TimeValue mediaDuration,
                           Fixed mediaRate);
OSErr AddMovieResource(Movie theMovie, short resRefNum, short *resId,
                       ConstStr255Param resName);
OSErr UpdateMovieResource(Movie theMovie, short resRefNum, short resId,
                          ConstStr255Param resName);


/* Read-only pointer references; metadata and supported PCM. */
OSErr NewMovieFromDataRef(Movie *m, short flags, short *id,
                          Handle dataRef, OSType dataRefType);
#endif

OSErr EnterMovies(void);
void ExitMovies(void);
OSErr GetMoviesError(void);
OSErr LoadMovieIntoRam(Movie theMovie, TimeValue time, TimeValue duration,
                       SInt32 flags);
void SetMovieActive(Movie theMovie, Boolean active);
Boolean GetMovieActive(Movie theMovie);
/* 8.8 fixed point; a negative volume is silent and keeps its magnitude. */
void SetMovieVolume(Movie theMovie, short volume);
short GetMovieVolume(Movie theMovie);
/* Only flags == 0 is supported. */
Movie NewMovie(SInt32 flags);
void DisposeMovie(Movie theMovie);
TimeScale GetMovieTimeScale(Movie theMovie);
/* Converts the duration, the active segment and the current time. */
void SetMovieTimeScale(Movie theMovie, TimeScale timeScale);
TimeValue GetMovieDuration(Movie theMovie);
/* currentTime, when not NULL, receives the time relative to the movie's
 * time base (32-bit only). */
TimeValue GetMovieTime(Movie theMovie, TimeRecord *currentTime);

#if !__LP64__
/* Time bases and callback events. Only a movie has a time base; its time is
 * the movie time and its rate the movie rate. Callbacks are called when the
 * movie is serviced (MoviesTask), whatever their type flags say. */
typedef struct TimeBaseRecord *TimeBase;
typedef struct CallBackRecord *QTCallBack;
typedef void (*QTCallBackProcPtr)(QTCallBack cb, long refCon);
typedef QTCallBackProcPtr QTCallBackUPP;

enum {
    triggerTimeFwd = 0x0001,
    triggerTimeBwd = 0x0002,
    triggerTimeEither = 0x0003,
    triggerRateLT = 0x0004,
    triggerRateGT = 0x0008,
    triggerRateEqual = 0x0010,
    triggerRateLTE = triggerRateLT | triggerRateEqual,
    triggerRateGTE = triggerRateGT | triggerRateEqual,
    triggerRateNotEqual = triggerRateGT | triggerRateEqual | triggerRateLT,
    triggerRateChange = 0,
    triggerAtStart = 0x0001,
    triggerAtStop = 0x0002
};

enum {
    callBackAtTime = 1,
    callBackAtRate = 2,
    callBackAtTimeJump = 3,
    callBackAtExtremes = 4,
    callBackAtTimeBaseDisposed = 5,
    callBackAtInterrupt = 0x8000,
    callBackAtDeferredTask = 0x4000
};

TimeBase GetMovieTimeBase(Movie theMovie);
TimeValue GetTimeBaseTime(TimeBase tb, TimeScale s, TimeRecord *tr);
Fixed GetTimeBaseRate(TimeBase tb);
QTCallBack NewCallBack(TimeBase tb, short cbType);
void DisposeCallBack(QTCallBack cb);
short GetCallBackType(QTCallBack cb);
TimeBase GetCallBackTimeBase(QTCallBack cb);
OSErr CallMeWhen(QTCallBack cb, QTCallBackUPP callBackProc, long refCon,
                 long param1, long param2, long param3);
void CancelCallBack(QTCallBack cb);
QTCallBackUPP NewQTCallBackUPP(QTCallBackProcPtr userRoutine);
void DisposeQTCallBackUPP(QTCallBackUPP userUPP);
void InvokeQTCallBackUPP(QTCallBack cb, long refCon, QTCallBackUPP userUPP);
#endif

#if !__LP64__
/* Movie file access. */
OSErr OpenMovieFile(const FSSpec *fileSpec, short *resRefNum, SInt8 permission);
OSErr CloseMovieFile(short resRefNum);
#endif

#include <QuickTime/QuickTimeMusic.h>

#if !__LP64__
/* The movie controller (Inside Macintosh: QuickTime Components). */
typedef ComponentInstance MovieController;

typedef Boolean (*MCActionFilterProcPtr)(MovieController mc, short *action,
                                         void *params);
typedef Boolean (*MCActionFilterWithRefConProcPtr)(MovieController mc,
    short action, void *params, long refCon);
typedef MCActionFilterProcPtr MCActionFilterUPP;
typedef MCActionFilterWithRefConProcPtr MCActionFilterWithRefConUPP;

/* The component type of movie controllers, and the request codes of the
 * standard controller's functions (Inside Macintosh: QuickTime Components,
 * chapter 2, "Movie Controller Components Reference"). */
enum { MovieControllerComponentType = 'play' };
enum {
    kMCSetMovieSelect = 2,
    kMCRemoveMovieSelect = 3,
    /* MCGetMovie(mc) is MCGetIndMovie(mc, 0) */
    kMCGetIndMovieSelect = 5,
    kMCIsPlayerEventSelect = 7,
    kMCSetActionFilterSelect = 8,
    kMCDoActionSelect = 9,
    kMCSetControllerAttachedSelect = 10,
    kMCIsControllerAttachedSelect = 11,
    kMCSetControllerPortSelect = 12,
    kMCGetControllerPortSelect = 13,
    kMCGetVisibleSelect = 14,
    kMCSetVisibleSelect = 15,
    kMCGetControllerBoundsRectSelect = 16,
    kMCSetControllerBoundsRectSelect = 17,
    kMCGetControllerBoundsRgnSelect = 18,
    kMCGetWindowRgnSelect = 19,
    kMCMovieChangedSelect = 20,
    kMCGetCurrentTimeSelect = 22,
    kMCNewAttachedControllerSelect = 23,
    kMCDrawSelect = 24,
    kMCActivateSelect = 25,
    kMCIdleSelect = 26,
    kMCKeySelect = 27,
    kMCClickSelect = 28,
    kMCEnableEditingSelect = 29,
    kMCIsEditingEnabledSelect = 30,
    kMCPositionControllerSelect = 36,
    kMCGetControllerInfoSelect = 37,
    kMCSetClipSelect = 40,
    kMCSetActionFilterWithRefConSelect = 45
};

/* NewMovieController and MCPositionController flags. */
enum {
    mcTopLeftMovie = 1 << 0,
    mcScaleMovieToFit = 1 << 1,
    mcWithBadge = 1 << 2,
    mcNotVisible = 1 << 3,
    mcWithFrame = 1 << 4,
    mcPositionDontInvalidate = 1 << 5
};

/* MCGetControllerInfo flags. */
enum {
    mcInfoUndoAvailable = 1 << 0,
    mcInfoCutAvailable = 1 << 1,
    mcInfoCopyAvailable = 1 << 2,
    mcInfoPasteAvailable = 1 << 3,
    mcInfoClearAvailable = 1 << 4,
    mcInfoHasSound = 1 << 5,
    mcInfoIsPlaying = 1 << 6,
    mcInfoIsLooping = 1 << 7,
    mcInfoIsInPalindrome = 1 << 8,
    mcInfoEditingEnabled = 1 << 9
};

/* Movie controller actions. */
enum {
    mcActionIdle = 1,
    mcActionDraw = 2,
    mcActionActivate = 3,
    mcActionDeactivate = 4,
    mcActionMouseDown = 5,
    mcActionKey = 6,
    mcActionPlay = 8,
    mcActionGoToTime = 12,
    mcActionSetVolume = 14,
    mcActionGetVolume = 15,
    mcActionStep = 18,
    mcActionSetLooping = 21,
    mcActionGetLooping = 22,
    mcActionSetLoopIsPalindrome = 23,
    mcActionGetLoopIsPalindrome = 24,
    mcActionSetGrowBoxBounds = 25,
    mcActionControllerSizeChanged = 26,
    mcActionSetSelectionBegin = 29,
    mcActionSetSelectionDuration = 30,
    mcActionSetKeysEnabled = 32,
    mcActionGetKeysEnabled = 33,
    mcActionSetPlaySelection = 34,
    mcActionGetPlaySelection = 35,
    mcActionSetUseBadge = 36,
    mcActionGetUseBadge = 37,
    mcActionSetFlags = 38,
    mcActionGetFlags = 39,
    mcActionSetPlayEveryFrame = 40,
    mcActionGetPlayEveryFrame = 41,
    mcActionGetPlayRate = 42,
    mcActionMovieClick = 45,
    mcActionSuspend = 46,
    mcActionResume = 47,
    mcActionGetSelectionBegin = 53,
    mcActionGetSelectionDuration = 54
};

#define MCGetMovie(mc) MCGetIndMovie(mc, 0)

MovieController NewMovieController(Movie theMovie, const Rect *movieRect,
                                   SInt32 someFlags);
void DisposeMovieController(MovieController mc);
ComponentResult MCSetMovie(MovieController mc, Movie theMovie,
                           WindowRef movieWindow, Point where);
ComponentResult MCRemoveMovie(MovieController mc);
Movie MCGetIndMovie(MovieController mc, short index);
ComponentResult MCNewAttachedController(MovieController mc, Movie theMovie,
                                        WindowRef movieWindow, Point where);
TimeValue MCGetCurrentTime(MovieController mc, TimeScale *scale);
ComponentResult MCMovieChanged(MovieController mc, Movie theMovie);
ComponentResult MCIsPlayerEvent(MovieController mc, const EventRecord *e);
ComponentResult MCDoAction(MovieController mc, short action, void *params);
ComponentResult MCIdle(MovieController mc);
ComponentResult MCDraw(MovieController mc, WindowRef window);
ComponentResult MCActivate(MovieController mc, WindowRef window,
                           Boolean activate);
ComponentResult MCKey(MovieController mc, SInt8 key, SInt32 modifiers);
ComponentResult MCClick(MovieController mc, WindowRef window, Point where,
                        SInt32 when, SInt32 modifiers);
ComponentResult MCSetActionFilter(MovieController mc,
                                  MCActionFilterUPP filter);
ComponentResult MCSetActionFilterWithRefCon(MovieController mc,
    MCActionFilterWithRefConUPP filter, long refCon);
MCActionFilterUPP NewMCActionFilterUPP(MCActionFilterProcPtr proc);
MCActionFilterWithRefConUPP NewMCActionFilterWithRefConUPP(
    MCActionFilterWithRefConProcPtr proc);
void DisposeMCActionFilterUPP(MCActionFilterUPP upp);
void DisposeMCActionFilterWithRefConUPP(MCActionFilterWithRefConUPP upp);
ComponentResult MCSetControllerBoundsRect(MovieController mc,
                                          const Rect *bounds);
ComponentResult MCGetControllerBoundsRect(MovieController mc, Rect *bounds);
RgnHandle MCGetControllerBoundsRgn(MovieController mc);
RgnHandle MCGetWindowRgn(MovieController mc, WindowRef window);
ComponentResult MCPositionController(MovieController mc, const Rect *movieRect,
                                     const Rect *controllerRect,
                                     SInt32 someFlags);
ComponentResult MCSetControllerPort(MovieController mc, CGrafPtr port);
CGrafPtr MCGetControllerPort(MovieController mc);
ComponentResult MCSetVisible(MovieController mc, Boolean visible);
ComponentResult MCGetVisible(MovieController mc);
ComponentResult MCSetControllerAttached(MovieController mc, Boolean attach);
ComponentResult MCIsControllerAttached(MovieController mc);
ComponentResult MCGetControllerInfo(MovieController mc, SInt32 *someFlags);
ComponentResult MCEnableEditing(MovieController mc, Boolean enabled);
ComponentResult MCIsEditingEnabled(MovieController mc);

OSErr PrerollMovie(Movie theMovie, TimeValue time, Fixed rate);
OSErr NewMovieFromHandle(Movie *theMovie, Handle h, short newMovieFlags,
                         Boolean *dataRefWasChanged);
#endif

#ifdef __cplusplus
}
#endif

void* AbortPrePrerollMovie(void);
void* AddCallBackToTimeBase(void);
void* AddClonedTrackToMovie(void);
void* AddEmptyTrackToMovie(void);
void* AddFilePreview(void);
void* AddImageDescriptionExtension(void);
void* AddMediaDataRef(void);
#if __LP64__
void* AddMediaSample(void);
#endif
void* AddMediaSample2(void);
void* AddMediaSampleFromEncodedFrame(void);
void* AddMediaSampleReference(void);
void* AddMediaSampleReferences(void);
void* AddMediaSampleReferences64(void);
void* AddMovieExecuteWiredActionsProc(void);
#if __LP64__
void* AddMovieResource(void);
#endif
void* AddMovieSelection(void);
void* AddMovieToStorage(void);
void* AddSampleTableEntriesToMedia(void);
void* AddSampleTableToMedia(void);
void* AddSoundDescriptionExtension(void);
#if !__LP64__
void AddTime(TimeRecord *dst, const TimeRecord *src);
#else
void* AddTime(void);
#endif
void* AddTrackReference(void);
void* AddUserData(void);
void* AddUserDataText(void);
void* AdjustMediaDisplayEndTimeToDecodeDuration(void);
void* AlignMatrix(void);
void* AlignScreenRect(void);
void* AlignWindow(void);
void* AttachMovieToCurrentThread(void);
void* AttachTimeBaseToCurrentThread(void);
void* AudioContextAddProcessor(void);
void* AudioContextCreateChildContext(void);
void* AudioContextDeferredStart(void);
void* AudioContextDispose(void);
void* AudioContextFinishStopping(void);
void* AudioContextGetFormat(void);
void* AudioContextGetParentContextCount(void);
void* AudioContextGetParentContextWithIndex(void);
void* AudioContextGetProcessorCount(void);
void* AudioContextGetProcessorWithIndex(void);
void* AudioContextGetRootContextCount(void);
void* AudioContextGetRootContextWithIndex(void);
void* AudioContextGetSupplier(void);
void* AudioContextInitialize(void);
void* AudioContextPrivateChannelProperty(void);
void* AudioContextPrivateComponentMessage(void);
void* AudioContextPrivateGetChannel(void);
void* AudioContextPrivateGetProcessor(void);
void* AudioContextPrivateInitializeContext(void);
void* AudioContextPrivateRelease(void);
void* AudioContextPrivateRetain(void);
void* AudioContextPrivateUninitializeContext(void);
void* AudioContextProtectedReset(void);
void* AudioContextRelease(void);
void* AudioContextRemoveProcessor(void);
void* AudioContextReset(void);
void* AudioContextRetain(void);
void* AudioContextSendMessage(void);
void* AudioContextSetFormat(void);
void* AudioContextSetSupplier(void);
void* AudioContextStart(void);
void* AudioContextStop(void);
void* AudioContextTask(void);
void* AudioContextUninitialize(void);
void* AudioEngineCreate(void);
void* AudioEngineCreateContext(void);
void* AudioEngineCreateContextWithDeviceDescription(void);
void* AudioEngineCreateContextWithPlist(void);
void* AudioEngineDispose(void);
void* AudioEngineInitialize(void);
void* AudioEngineRelease(void);
void* AudioEngineRetain(void);
void* AudioEngineUninitialize(void);
void* AuthHGetAuthenticationInfo(void);
void* AuthHSetAuthenticationInfo(void);
void* BMPCompressorSetEmitHeader(void);
void* BeginFullScreen(void);
#if __LP64__
void* BeginMediaEdits(void);
#endif
void* BlendBlitterSetBlendValue(void);
void* BlitterPreflight(void);
void* BlitterRenderFrame(void);
void* BlitterSetDest(void);
void* BlitterSetSource(void);
void* BumpMediaSeed(void);
void* BumpTrackSeed(void);
void* CDSequenceBusy(void);
void* CDSequenceChangedSourceData(void);
void* CDSequenceDisposeDataSource(void);
void* CDSequenceDisposeMemory(void);
void* CDSequenceEnd(void);
void* CDSequenceEquivalentImageDescription(void);
void* CDSequenceEquivalentImageDescriptionS(void);
void* CDSequenceFlush(void);
void* CDSequenceGetDataSource(void);
void* CDSequenceInvalidate(void);
void* CDSequenceNewDataSource(void);
void* CDSequenceNewMemory(void);
void* CDSequenceSetSourceData(void);
void* CDSequenceSetSourceDataQueue(void);
void* CDSequenceSetTimeBase(void);
void* CGDataImportGetInfo(void);
void* CGDataImportGetMimeTypes(void);
void* CGDataImportNewAtomContainerFromData(void);
void* CGDataImportSetInfo(void);
void* CGFileCacheClear(void);
void* CGFileCacheCloseFile(void);
void* CGFileCacheFlush(void);
void* CGFileCacheGetData(void);
void* CGFileCacheGetDataRef(void);
void* CGFileCacheGetFileSize(void);
void* CGFileCacheGetFileSpec(void);
void* CGFileCacheGetLastModified(void);
void* CGFileCacheGetMIMEType(void);
void* CGFileCacheGetMacOSFileType(void);
void* CGFileCacheInitialize(void);
void* CGFileCacheIsCached(void);
void* CGFileCacheOpenForRead(void);
void* CGFileCacheOpenForWrite(void);
void* CGFileCachePutData(void);
void* CGFileCacheRemoveFile(void);
void* CGFileCacheSetDataRef(void);
void* CGFileCacheSetLastModified(void);
void* CGFileCacheSetMIMEType(void);
void* CGFileCacheSetMacOSFileType(void);
void* CGSubscriptionGetInfo(void);
void* CGSubscriptionGetNotificationProc(void);
void* CGSubscriptionGetSettings(void);
void* CGSubscriptionIdle(void);
void* CGSubscriptionInitialize(void);
void* CGSubscriptionSetInfo(void);
void* CGSubscriptionSetNotificationProc(void);
void* CGSubscriptionSetSettings(void);
void* CGSubscriptionUpdate(void);
void* CallComponentExecuteWiredAction(void);
#if __LP64__
void* CallMeWhen(void);
#endif
void* CallQTProgressProc(void);
void* CanQuickTimeOpenDataRef(void);
void* CanQuickTimeOpenFile(void);
#if __LP64__
void* CancelCallBack(void);
#endif
void* CapsLockDown(void);
void* ChannelGuideAddSubscription(void);
void* ChannelGuideBeginSubscriptionEdits(void);
void* ChannelGuideBeginSubscriptionIterator(void);
void* ChannelGuideChangedSubscription(void);
void* ChannelGuideEndSubscriptionEdits(void);
void* ChannelGuideEndSubscriptionIterator(void);
void* ChannelGuideGetNextSubscription(void);
void* ChannelGuideGetSubscriptionAtom(void);
void* ChannelGuideGetSubscriptionCount(void);
void* ChannelGuideGetSubscriptionFlags(void);
void* ChannelGuideHasSubscription(void);
void* ChannelGuideIdle(void);
void* ChannelGuideInitialize(void);
void* ChannelGuideReleaseSubscriptionAtom(void);
void* ChannelGuideRemoveSubscription(void);
void* ChannelGuideSetSubscriptionDataRef(void);
void* ChannelGuideSetSubscriptionFlags(void);
void* ChannelGuideSetSubscriptionIndex(void);
void* ChannelGuideSetSubscriptionPosition(void);
void* ChannelGuideSetSubscriptionTitle(void);
void* ChannelGuideUpdateDefaults(void);
void* ChannelGuideUpdateSubscription(void);
void* CheckQuickTimeRegistration(void);
void* CheckQuickTimeVersionRegistration(void);
void* ChooseMovieClock(void);
void* ChromaBlitterSetKeyColor(void);
void* ClearMovieChanged(void);
void* ClearMovieSelection(void);
void* ClearMoviesStickyError(void);
void* ClockCallMeWhen(void);
void* ClockCancelCallBack(void);
void* ClockDisposeCallBack(void);
void* ClockGetFastDispatchInfo(void);
void* ClockGetRate(void);
void* ClockGetRateChangeConstraints(void);
void* ClockGetSampleForHostTime(void);
void* ClockGetTime(void);
void* ClockGetTimesForRateChange(void);
void* ClockNewCallBack(void);
void* ClockRateChanged(void);
void* ClockSetAudioDeviceUID(void);
void* ClockSetSampleOffset(void);
void* ClockSetSampleOffsetAndLatency(void);
void* ClockSetTimeBase(void);
void* ClockStartStopChanged(void);
void* ClockTimeChanged(void);
void* ClockUpdateSoundSamples64(void);
void* ClockUpdateSoundSamplesAndTimeStamp(void);
void* CloneRgn(void);
#if __LP64__
void* CloseMovieFile(void);
#endif
void* CloseMovieStorage(void);
void* ClosedCaptionGetCCData(void);
void* ClosedCaptionGetRawText(void);
void* ClosedCaptionGetText(void);
void* ClosedCaptionGetTimeBase(void);
void* ClosedCaptionIdle(void);
void* ClosedCaptionPause(void);
void* ClosedCaptionPrepare(void);
void* ClosedCaptionRelease(void);
void* ClosedCaptionResetCaption(void);
void* ClosedCaptionSetTimeBase(void);
void* ClosedCaptionStop(void);
void* CodecCopyBits(void);
void* CodecManagerVersion(void);
void* CommandDown(void);
void* CompAdd(void);
void* CompCompare(void);
void* CompDiv(void);
void* CompFixMul(void);
void* CompMul(void);
void* CompMulDiv(void);
void* CompMulDivTrunc(void);
void* CompNeg(void);
void* CompShift(void);
void* CompSquareRoot(void);
void* CompSub(void);
void* ComplexTransformRgn(void);
void* ComponentMessageCoerceValueToType(void);
void* ComponentMessageGetSpatialProperty(void);
void* ComponentMessageSetSpatialProperty(void);
void* CompressImage(void);
void* CompressPicture(void);
void* CompressPictureFile(void);
void* CompressSequenceBegin(void);
void* CompressSequenceFrame(void);
void* ControlDown(void);
void* ConvertDataRefToMovieDataRef(void);
void* ConvertFileToMovieFile(void);
void* ConvertImage(void);
void* ConvertMovieToDataRef(void);
void* ConvertMovieToFile(void);
void* ConvertTime(void);
void* ConvertTimeAtRate1(void);
#if !__LP64__
void ConvertTimeScale(TimeRecord *record, TimeScale scale);
#else
void* ConvertTimeScale(void);
#endif
void* ConvertTimeToClockTime(void);
void* CookieHGetCookie(void);
void* CookieHSetCookie(void);
void* CoolCopyRgn(void);
void* CopyComponentInterfaceDictionary(void);
void* CopyHandleData(void);
void* CopyMatrix(void);
void* CopyMediaMutableSampleTable(void);
void* CopyMediaUserData(void);
void* CopyMovieSelection(void);
void* CopyMovieSettings(void);
void* CopyMovieUserData(void);
void* CopyMutableSampleTableFromMediaEntries(void);
void* CopyTrackSettings(void);
void* CopyTrackUserData(void);
void* CopyUserData(void);
void* CountImageDescriptionExtensionType(void);
void* CountUserDataType(void);
void* CreateComponentInterfaceDictionaryFromXMLData(void);
void* CreateComponentMessage(void);
void* CreateMovieControl(void);
#if __LP64__
void* CreateMovieFile(void);
#endif
void* CreateMovieFileUnicode(void);
void* CreateMovieFile_priv(void);
void* CreateMovieStorage(void);
void* CreateQuickTimeErrorDialog(void);
void* CreateShortcutMovieFile(void);
void* CurveAddAtomToVectorStream(void);
void* CurveAddPathAtomToVectorStream(void);
void* CurveAddZeroAtomToVectorStream(void);
void* CurveCountPointsInPath(void);
void* CurveCreateVectorStream(void);
void* CurveDrawPath(void);
void* CurveDrawPathSetup(void);
void* CurveDrawPathTeardown(void);
void* CurveFindFirstXY(void);
void* CurveGetAtomDataFromVectorStream(void);
void* CurveGetLength(void);
void* CurveGetNearestPathPoint(void);
void* CurveGetPathPoint(void);
void* CurveInsertPointIntoPath(void);
void* CurveLengthToPoint(void);
void* CurveNewPath(void);
void* CurvePathPointToLength(void);
void* CurveSetPathPoint(void);
void* CutMovieSelection(void);
void* DataCodecBeginInterruptSafe(void);
void* DataCodecCompress(void);
void* DataCodecCompressPartial(void);
void* DataCodecDecompress(void);
void* DataCodecDecompressPartial(void);
void* DataCodecEndInterruptSafe(void);
void* DataCodecGetCompressBufferSize(void);
void* DataHAddMovie(void);
void* DataHAppend64(void);
void* DataHCanUseDataRef(void);
void* DataHCloseForRead(void);
void* DataHCloseForWrite(void);
void* DataHCompareDataRef(void);
void* DataHCreateFile(void);
void* DataHCreateFileWithFlags(void);
void* DataHDeleteFile(void);
void* DataHDoesBuffer(void);
void* DataHExchangeFiles(void);
void* DataHFinishData(void);
void* DataHFlushCache(void);
void* DataHFlushData(void);
void* DataHFrameAdvanceMovie(void);
void* DataHFrameRewindMovie(void);
void* DataHGetAvailableFileSize(void);
void* DataHGetAvailableFileSize64(void);
void* DataHGetBufferSpecs(void);
void* DataHGetCacheSizeLimit(void);
void* DataHGetChapterList(void);
void* DataHGetData(void);
void* DataHGetDataAvailability(void);
void* DataHGetDataAvailability64(void);
void* DataHGetDataInBuffer(void);
void* DataHGetDataRate(void);
void* DataHGetDataRef(void);
void* DataHGetDataRefAsType(void);
void* DataHGetDataRefExtension(void);
void* DataHGetDataRefWithAnchor(void);
void* DataHGetDeviceIndex(void);
void* DataHGetFileName(void);
void* DataHGetFileNameCFString(void);
void* DataHGetFileSize(void);
void* DataHGetFileSize64(void);
void* DataHGetFileSizeAsync(void);
void* DataHGetFileTypeOrdering(void);
void* DataHGetFreeSpace(void);
void* DataHGetFreeSpace64(void);
void* DataHGetInfo(void);
void* DataHGetInfoFlags(void);
void* DataHGetLastModified(void);
void* DataHGetMIMEType(void);
void* DataHGetMIMETypeAsync(void);
void* DataHGetMacOSFileType(void);
void* DataHGetMovie(void);
void* DataHGetMovieWithFlags(void);
void* DataHGetPreferredBlockSize(void);
void* DataHGetScheduleAheadTime(void);
void* DataHGetTemporaryDataRefCapabilities(void);
void* DataHGetVolumeList(void);
void* DataHInit(void);
void* DataHIsStreamingDataHandler(void);
void* DataHLoadIntoRam(void);
void* DataHMoveFile(void);
void* DataHOpenForRead(void);
void* DataHOpenForWrite(void);
void* DataHPlaybackHints(void);
void* DataHPlaybackHints64(void);
void* DataHPlaybackTimeHints(void);
void* DataHPollRead(void);
void* DataHPreallocate(void);
void* DataHPreallocate64(void);
void* DataHPreextend(void);
void* DataHPreextend64(void);
void* DataHPutData(void);
void* DataHReadAsync(void);
void* DataHRenameFile(void);
void* DataHResolveDataRef(void);
void* DataHScheduleData(void);
void* DataHScheduleData64(void);
void* DataHSeek(void);
void* DataHSetCacheSizeLimit(void);
void* DataHSetDataRef(void);
void* DataHSetDataRefExtension(void);
void* DataHSetDataRefWithAnchor(void);
void* DataHSetFileSize(void);
void* DataHSetFileSize64(void);
void* DataHSetIdleManager(void);
void* DataHSetInfo(void);
void* DataHSetLastModified(void);
void* DataHSetMacOSFileType(void);
void* DataHSetMovieUsageFlags(void);
void* DataHSetRate(void);
void* DataHSetTimeBase(void);
void* DataHSetTimeHints(void);
void* DataHTask(void);
void* DataHUpdateMovie(void);
void* DataHUseTemporaryDataRef(void);
void* DataHWrite(void);
void* DataHWrite64(void);
void* DbgAssert(void);
void* DbgBreakPoint(void);
void* DbgPrint(void);
void* DbgPrintMessage(void);
void* DbgSetTraceUsingMediaKeys(void);
void* DbgTrace(void);
void* DecompressSequenceBegin(void);
void* DecompressSequenceBeginS(void);
void* DecompressSequenceFrame(void);
void* DecompressSequenceFrameS(void);
void* DecompressSequenceFrameWhen(void);
void* DeleteIndexedComponentMessageParameter(void);
void* DeleteMovieFile(void);
void* DeleteMovieFileUnicode(void);
void* DeleteMovieSegment(void);
void* DeleteMovieStorage(void);
void* DeleteNamedComponentMessageParameter(void);
void* DeleteTrackReference(void);
#if !__LP64__
OSErr DeleteTrackSegment(Track track, TimeValue startTime, TimeValue duration);
#else
void* DeleteTrackSegment(void);
#endif
void* DequeueSyncTask(void);
void* DequeueSyncTaskFromTimeBaseThread(void);
void* DetachMovieFromCurrentThread(void);
void* DetachTimeBaseFromCurrentThread(void);
void* DisposeActionsUPP(void);
void* DisposeAllSprites(void);
void* DisposeBlitterUPP(void);
void* DisposeCDataHandlerUPP(void);
void* DisposeCGNotificationUPP(void);
#if __LP64__
void* DisposeCallBack(void);
#endif
void* DisposeCancelledDataUPP(void);
void* DisposeCharDataHandlerUPP(void);
void* DisposeCodecNameList(void);
void* DisposeCommentHandlerUPP(void);
void* DisposeCursorNotify(void);
void* DisposeDataHCompletionUPP(void);
void* DisposeDoMCActionUPP(void);
void* DisposeEndDocumentHandlerUPP(void);
void* DisposeEndElementHandlerUPP(void);
void* DisposeEraseUPP(void);
void* DisposeExitToShellUPP(void);
void* DisposeForEachMediaUPP(void);
void* DisposeForEachTrackUPP(void);
void* DisposeGetAtomLeafUPP(void);
void* DisposeGetMoreMovieDataUPP(void);
void* DisposeGetMovieUPP(void);
void* DisposeICMAlignmentUPP(void);
void* DisposeICMCompletionUPP(void);
void* DisposeICMConvertDataFormatUPP(void);
void* DisposeICMCursorShieldedUPP(void);
void* DisposeICMDataUPP(void);
void* DisposeICMFlushUPP(void);
void* DisposeICMMemoryDisposedUPP(void);
void* DisposeICMProgressUPP(void);
void* DisposeImageCodecDrawBandCompleteUPP(void);
void* DisposeImageCodecMPDrawBandUPP(void);
void* DisposeImageCodecTimeTriggerUPP(void);
#if __LP64__
void* DisposeMCActionFilterUPP(void);
void* DisposeMCActionFilterWithRefConUPP(void);
#endif
void* DisposeMCActionNotificationUPP(void);
void* DisposeMatte(void);
#if __LP64__
void* DisposeMovieController(void);
#endif
void* DisposeMovieDrawingCompleteUPP(void);
void* DisposeMovieEditState(void);
void* DisposeMovieExecuteWiredActionsUPP(void);
void* DisposeMovieExportGetDataUPP(void);
void* DisposeMovieExportGetPropertyUPP(void);
void* DisposeMovieExportStageReachedCallbackUPP(void);
void* DisposeMoviePrePrerollCompleteUPP(void);
void* DisposeMoviePreviewCallOutUPP(void);
void* DisposeMovieProgressUPP(void);
void* DisposeMovieRgnCoverUPP(void);
void* DisposeMovieTrack(void);
void* DisposeMoviesErrorUPP(void);
void* DisposeMusicMIDIReadHookUPP(void);
void* DisposeMusicMIDISendUPP(void);
void* DisposeMusicOfflineDataUPP(void);
void* DisposePBOpenUPP(void);
void* DisposePrePrerollCompleteUPP(void);
void* DisposePreprocessInstructionHandlerUPP(void);
void* DisposePutNeedRoomUPP(void);
void* DisposePutPatchLongUPP(void);
void* DisposeQDPixUPP(void);
void* DisposeQTAllDataDoneCompleteUPP(void);
void* DisposeQTAllocatorAllocateUPP(void);
void* DisposeQTAllocatorDisposeAllocatorUPP(void);
void* DisposeQTAllocatorFreeUPP(void);
void* DisposeQTAllocatorReallocateUPP(void);
void* DisposeQTBandwidthNotificationUPP(void);
#if __LP64__
void* DisposeQTCallBackUPP(void);
#endif
void* DisposeQTComponentPropertyListenerFilterUPP(void);
void* DisposeQTComponentPropertyListenerUPP(void);
void* DisposeQTDRMPrivAPICallBackUPP(void);
void* DisposeQTDataDoneCompleteUPP(void);
void* DisposeQTDataStashValueDisposeUPP(void);
void* DisposeQTEffectListFilterUPP(void);
void* DisposeQTFlattenCallBackUPP(void);
void* DisposeQTGenerateHashValueUPP(void);
void* DisposeQTHashKeysAreEqualUPP(void);
void* DisposeQTMemPoolCallBackUPP(void);
void* DisposeQTMessageDispatchUPP(void);
void* DisposeQTMissingSoftwareCallbackUPP(void);
void* DisposeQTMoviePropertyListenerUPP(void);
void* DisposeQTMovieStatusPropertyListenerUPP(void);
void* DisposeQTNextTaskNeededSoonerCallbackUPP(void);
void* DisposeQTProcessPropertyListenerUPP(void);
void* DisposeQTReleaseKeyAndValueUPP(void);
void* DisposeQTRestrictions(void);
void* DisposeQTRetainKeyAndValueUPP(void);
void* DisposeQTSDataDispatchFilterUPP(void);
void* DisposeQTSDialogSettingsUPP(void);
void* DisposeQTSModalFilterUPP(void);
void* DisposeQTSNotificationUPP(void);
void* DisposeQTSPanelFilterUPP(void);
void* DisposeQTSSourcerDataReleaseUPP(void);
void* DisposeQTSStreamModuleUPP(void);
void* DisposeQTSTrackHinterProgressUPP(void);
void* DisposeQTSyncTaskUPP(void);
void* DisposeQTTrackPropertyListenerUPP(void);
void* DisposeQTUpdateMovieProfileCallbackUPP(void);
void* DisposeQTUpdateTrackProfileCallbackUPP(void);
void* DisposeQTVRBackBufferImagingUPP(void);
void* DisposeQTVREnteringNodeUPP(void);
void* DisposeQTVRImagingCompleteUPP(void);
void* DisposeQTVRInterceptUPP(void);
void* DisposeQTVRLeavingNodeUPP(void);
void* DisposeQTVRMouseOverHotSpotUPP(void);
void* DisposeQTWorkContextDataReleaseUPP(void);
void* DisposeQuickTimeErrorDialog(void);
void* DisposeRTPMPDataReleaseUPP(void);
void* DisposeRTPPBCallbackUPP(void);
void* DisposeRemapTable(void);
void* DisposeSCModalFilterUPP(void);
void* DisposeSCModalHookUPP(void);
void* DisposeSFModalFilterUPP(void);
void* DisposeSGAddFrameBottleUPP(void);
void* DisposeSGCompressBottleUPP(void);
void* DisposeSGCompressCompleteBottleUPP(void);
void* DisposeSGDataUPP(void);
void* DisposeSGDisplayBottleUPP(void);
void* DisposeSGDisplayCompressBottleUPP(void);
void* DisposeSGGrabBottleUPP(void);
void* DisposeSGGrabCompleteBottleUPP(void);
void* DisposeSGGrabCompressCompleteBottleUPP(void);
void* DisposeSGModalFilterUPP(void);
void* DisposeSGTransferFrameBottleUPP(void);
void* DisposeSHChunkDataReleaseUPP(void);
void* DisposeSHNotificationUPP(void);
void* DisposeSHSendDataUPP(void);
void* DisposeSequenceFilterDataUPP(void);
void* DisposeSprite(void);
void* DisposeSpriteWorld(void);
void* DisposeStartDocumentHandlerUPP(void);
void* DisposeStartElementHandlerUPP(void);
void* DisposeStdPixUPP(void);
void* DisposeTextMediaUPP(void);
void* DisposeTimeBase(void);
void* DisposeTrackEditState(void);
void* DisposeTrackMedia(void);
void* DisposeTrackTransferUPP(void);
#if __LP64__
void* DisposeTuneCallBackUPP(void);
void* DisposeTunePlayCallBackUPP(void);
#endif
void* DisposeTweenerDataUPP(void);
void* DisposeUpdaterAppHandleMenuEventUPP(void);
void* DisposeUseThisTrackForTimeTableUPP(void);
void* DisposeUserData(void);
void* DisposeVdigIntUPP(void);
void* DisposeYUVPtrsUPP(void);
void* DoMovieUpdateCheck(void);
void* DragAlignedGrayRgn(void);
void* DragAlignedWindow(void);
void* DrawPictureFile(void);
void* DrawTrimmedPicture(void);
void* DrawTrimmedPictureFile(void);
void* EndFullScreen(void);
#if __LP64__
void* EndMediaEdits(void);
#endif
void* EndianCommonChunk_NtoB(void);
void* EndianContainerChunk_NtoB(void);
void* EndianExtCommonChunk_NtoB(void);
void* EndianMatrixRecord_BtoN(void);
void* EndianModifierTrackGraphicsModeRecord_BtoN(void);
void* EndianSoundDataChunk_NtoB(void);
void* EndianVersionChunk_NtoB(void);
void* EnterMoviesOnThread(void);
void* EqualHandles(void);
void* EqualMatrix(void);
void* ExecuteCallBack(void);
void* ExitMoviesOnThread(void);
void* ExtendMediaDecodeDurationToDisplayEndTime(void);
void* FCompressImage(void);
void* FCompressPicture(void);
void* FCompressPictureFile(void);
void* FDecompressImage(void);
void* FSSpecEqual(void);
void* FindCodec(void);
void* FixExp2(void);
void* FixLog2(void);
void* FixMulDiv(void);
void* FixPow(void);
void* FlashMediaDoButtonActions(void);
void* FlashMediaFrameLabelToMovieTime(void);
void* FlashMediaFrameNumberToMovieTime(void);
void* FlashMediaGetDisplayedFrameNumber(void);
void* FlashMediaGetFlashVariable(void);
void* FlashMediaGetRefConBounds(void);
void* FlashMediaGetRefConID(void);
void* FlashMediaGetSupportedSwfVersion(void);
void* FlashMediaIDToRefCon(void);
void* FlashMediaSetFlashVariable(void);
void* FlashMediaSetPan(void);
void* FlashMediaSetZoom(void);
void* FlashMediaSetZoomRect(void);
void* FlattenMovie(void);
void* FlattenMovieData(void);
void* FlattenMovieDataToDataRef(void);
void* FlattenMovieDataWithProc(void);
void* FracSinCos(void);
void* FullScreenBeginPresentation(void);
void* FullScreenEndPresentation(void);
void* GDBDumpVisualStats(void);
void* GDBResetVisualStats(void);
void* GDGetScale(void);
void* GDHasScale(void);
void* GDSetScale(void);
void* GenerateMovieApertureModeDimensions(void);
void* GenerateTrackApertureModeDimensions(void);
void* GetAtomID(void);
void* GetAtomList(void);
void* GetBestDeviceRect(void);
void* GetCSequenceDataRateParams(void);
void* GetCSequenceFrameNumber(void);
void* GetCSequenceKeyFrameRate(void);
void* GetCSequenceMaxCompressionSize(void);
void* GetCSequencePrevBuffer(void);
#if __LP64__
void* GetCallBackTimeBase(void);
#endif
#if __LP64__
void* GetCallBackType(void);
#endif
void* GetCodecInfo(void);
void* GetCodecNameList(void);
void* GetComponentMessageAttribute(void);
void* GetComponentMessageAttributesBulk(void);
void* GetComponentMessageClassAndID(void);
void* GetComponentMessageParamCount(void);
void* GetComponentMessageReplyHasBeenSent(void);
void* GetComponentMessageStatus(void);
void* GetComponentMessageTime(void);
void* GetComponentPropertiesBulk(void);
void* GetComponentPropertyAsType(void);
void* GetCompressedImageSize(void);
void* GetCompressedPixMapInfo(void);
void* GetCompressionTime(void);
void* GetDSequenceImageBuffer(void);
void* GetDSequenceMatrix(void);
void* GetDSequenceNonScheduledDisplayDirection(void);
void* GetDSequenceNonScheduledDisplayTime(void);
void* GetDSequenceScreenBuffer(void);
void* GetDataHandler(void);
void* GetFirstCallBack(void);
void* GetFixedSizeAtom(void);
void* GetHandleAtom(void);
void* GetHandlerAtom(void);
void* GetImageDescriptionCTable(void);
void* GetImageDescriptionExtension(void);
void* GetIndexedComponentMessageParameter(void);
void* GetIndexedComponentMessageParameterInfo(void);
void* GetLockedFixedSizeAtom(void);
void* GetMP4ASBDfromESDS(void);
void* GetMatrixType(void);
void* GetMaxCompressionSize(void);
void* GetMaxLoadedTimeInMovie(void);
void* GetMediaAdvanceDecodeTime(void);
void* GetMediaBoundaryTimes(void);
void* GetMediaCreationTime(void);
void* GetMediaDataHandler(void);
void* GetMediaDataHandlerDescription(void);
void* GetMediaDataRef(void);
void* GetMediaDataRefCount(void);
void* GetMediaDataSize(void);
void* GetMediaDataSize64(void);
void* GetMediaDataSizeTime64(void);
void* GetMediaDecodeDuration(void);
void* GetMediaDisplayDuration(void);
void* GetMediaDisplayEndTime(void);
void* GetMediaDisplayStartTime(void);
#if __LP64__
void* GetMediaDuration(void);
#endif
void* GetMediaHandler(void);
#if __LP64__
void* GetMediaHandlerDescription(void);
#endif
void* GetMediaInputMap(void);
void* GetMediaLanguage(void);
void* GetMediaModificationTime(void);
void* GetMediaNextInterestingDecodeTime(void);
void* GetMediaNextInterestingDisplayTime(void);
#if __LP64__
void* GetMediaNextInterestingTime(void);
#endif
void* GetMediaPlayHints(void);
void* GetMediaPreferredChunkSize(void);
void* GetMediaPropertyAtom(void);
void* GetMediaQuality(void);
#if __LP64__
void* GetMediaSample(void);
#endif
void* GetMediaSample2(void);
#if __LP64__
void* GetMediaSampleCount(void);
void* GetMediaSampleDescription(void);
void* GetMediaSampleDescriptionCount(void);
#endif
void* GetMediaSampleReference(void);
void* GetMediaSampleReferences(void);
void* GetMediaSampleReferences64(void);
void* GetMediaSeed(void);
void* GetMediaShadowSync(void);
void* GetMediaSyncSampleCount(void);
#if __LP64__
void* GetMediaTimeScale(void);
#endif
void* GetMediaTrack(void);
void* GetMediaUserData(void);
void* GetMovieActiveSegment(void);
void* GetMovieAnchorDataRef(void);
void* GetMovieAudioBalance(void);
void* GetMovieAudioContext(void);
void* GetMovieAudioFade(void);
void* GetMovieAudioFrequencyLevels(void);
void* GetMovieAudioFrequencyMeteringBandFrequencies(void);
void* GetMovieAudioFrequencyMeteringNumBands(void);
void* GetMovieAudioGain(void);
void* GetMovieAudioMute(void);
void* GetMovieAudioVolumeLevels(void);
void* GetMovieAudioVolumeMeteringEnabled(void);
void* GetMovieBoundsRgn(void);
#if __LP64__
void* GetMovieBox(void);
#endif
void* GetMovieClipRgn(void);
void* GetMovieColorTable(void);
void* GetMovieCompositeBufferFlags(void);
void* GetMovieCoverProcs(void);
void* GetMovieCreationTime(void);
void* GetMovieDataSize(void);
void* GetMovieDataSize64(void);
void* GetMovieDefaultDataRef(void);
void* GetMovieDisplayBoundsRgn(void);
void* GetMovieDisplayClipRgn(void);
void* GetMovieEffectiveRate(void);
void GetMovieGWorld(Movie theMovie, CGrafPtr *port, GDHandle *gdh);
void* GetMovieIdleManager(void);
void* GetMovieImporterForDataRef(void);
#if __LP64__
void* GetMovieIndTrack(void);
void* GetMovieIndTrackType(void);
#endif
void* GetMovieLoadState(void);
void* GetMovieMatrix(void);
void* GetMovieMaxBitDepth(void);
void* GetMovieModificationTime(void);
void* GetMovieNaturalBoundsRect(void);
void* GetMovieNextInterestingTime(void);
void* GetMovieParentTrack(void);
void* GetMoviePict(void);
void* GetMoviePosterPict(void);
void* GetMoviePosterTime(void);
Fixed GetMoviePreferredRate(Movie theMovie);
#if __LP64__
void* GetMoviePreferredVolume(void);
#else
short GetMoviePreferredVolume(Movie theMovie);
#endif
void* GetMoviePreviewMode(void);
void* GetMoviePreviewTime(void);
void* GetMovieProgressProc(void);
void* GetMoviePropertyAtom(void);
void* GetMovieQTList(void);
Fixed GetMovieRate(Movie theMovie);
void* GetMovieRateChangeConstraints(void);
void* GetMovieSeed(void);
void* GetMovieSegmentDisplayBoundsRgn(void);
void* GetMovieSelection(void);
void* GetMovieStatus(void);
void* GetMovieThreadAttachState(void);
#if __LP64__
void* GetMovieTimeBase(void);
#endif
void* GetMovieTrack(void);
#if __LP64__
void* GetMovieTrackCount(void);
#endif
void* GetMovieUserData(void);
void* GetMovieVisualBrightness(void);
void* GetMovieVisualContext(void);
void* GetMovieVisualContrast(void);
void* GetMovieVisualHue(void);
void* GetMovieVisualSaturation(void);
void* GetMoviesStickyError(void);
void* GetNamedComponentMessageParameter(void);
void* GetNamedComponentMessageParameterInfo(void);
void* GetNextCallBack(void);
void* GetNextImageDescriptionExtensionType(void);
void* GetNextTrackForCompositing(void);
void* GetNextTrackReferenceType(void);
void* GetNextUserDataType(void);
void* GetOriginalTrackEnabled(void);
void* GetPictureFileHeader(void);
void* GetPosterBox(void);
void* GetPrevTrackForCompositing(void);
void* GetPublicOfSize(void);
void* GetQTContextProperty(void);
void* GetQTContextPropertyInfo(void);
void* GetQuickTimePreference(void);
void* GetQuickTimePreferences(void);
void* GetQuickTimePreferencesForReading(void);
void* GetQuickTimePreferencesForWriting(void);
void* GetSimilarity(void);
void* GetSizedPublic(void);
#if __LP64__
void* GetSoundDescriptionExtension(void);
#endif
void* GetSpriteProperty(void);
void* GetTimeBaseEffectiveRate(void);
void* GetTimeBaseFlags(void);
void* GetTimeBaseMasterClock(void);
void* GetTimeBaseMasterOffsetTimeBase(void);
void* GetTimeBaseMasterTimeBase(void);
void* GetTimeBasePrerollRate(void);
#if __LP64__
void* GetTimeBaseRate(void);
#endif
void* GetTimeBaseRateChangeStatus(void);
void* GetTimeBaseStartTime(void);
void* GetTimeBaseStatus(void);
void* GetTimeBaseStopTime(void);
void* GetTimeBaseThreadAttachState(void);
#if __LP64__
void* GetTimeBaseTime(void);
#endif
void* GetTimeBaseTimesForLastChange(void);
void* GetTrackActiveSegment(void);
void* GetTrackAlternate(void);
void* GetTrackAudioGain(void);
void* GetTrackAudioMute(void);
void* GetTrackAudioVolumeLevels(void);
void* GetTrackAudioVolumeMeteringEnabled(void);
void* GetTrackBoundsRgn(void);
void* GetTrackClipRgn(void);
void* GetTrackCreationTime(void);
void* GetTrackDataSize(void);
void* GetTrackDataSize64(void);
void* GetTrackDimensions(void);
void* GetTrackDisplayBoundsRgn(void);
void* GetTrackDisplayMatrix(void);
void* GetTrackDisplayRgn(void);
#if !__LP64__
TimeValue GetTrackDuration(Track track);
#else
void* GetTrackDuration(void);
#endif
void* GetTrackEditCount(void);
void* GetTrackEditIndex(void);
void* GetTrackEditInfo(void);
#if !__LP64__
Fixed GetTrackEditRate(Track track, TimeValue atTime);
#else
void* GetTrackEditRate(void);
#endif
void* GetTrackEditRate64(void);
void* GetTrackEnabled(void);
void* GetTrackID(void);
void* GetTrackIndReferenced(void);
void* GetTrackLayer(void);
void* GetTrackLoadSettings(void);
void* GetTrackMatrix(void);
void* GetTrackMatte(void);
#if __LP64__
void* GetTrackMedia(void);
#endif
void* GetTrackModificationTime(void);
void* GetTrackMovie(void);
void* GetTrackMovieBoundsRgn(void);
#if !__LP64__
void GetTrackNextInterestingTime(Track track, short interestingTimeFlags, TimeValue time, Fixed rate, TimeValue *interestingTime, TimeValue *interestingDuration);
#else
void* GetTrackNextInterestingTime(void);
#endif
#if !__LP64__
TimeValue GetTrackOffset(Track track);
#else
void* GetTrackOffset(void);
#endif
void* GetTrackPict(void);
void* GetTrackReference(void);
void* GetTrackReferenceCount(void);
void* GetTrackSeed(void);
void* GetTrackSegmentDisplayBoundsRgn(void);
void* GetTrackSoundLocalizationSettings(void);
void* GetTrackStatus(void);
void* GetTrackUsage(void);
void* GetTrackUserData(void);
void* GetTrackVolume(void);
void* GetUUIDImageDescriptionExtension(void);
void* GetUUIDSoundDescriptionExtension(void);
void* GetUserData(void);
void* GetUserDataAtom(void);
void* GetUserDataItem(void);
void* GetUserDataText(void);
void* GetWarholVersion(void);
void GoToBeginningOfMovie(Movie theMovie);
void GoToEndOfMovie(Movie theMovie);
void* GraphicsExportCanTranscode(void);
void* GraphicsExportCanUseCompressor(void);
void* GraphicsExportDoExport(void);
void* GraphicsExportDoStandaloneExport(void);
void* GraphicsExportDoTranscode(void);
void* GraphicsExportDoUseCompressor(void);
void* GraphicsExportDrawInputImage(void);
void* GraphicsExportGetColorSyncProfile(void);
void* GraphicsExportGetColorTable(void);
void* GraphicsExportGetCompressionMethod(void);
void* GraphicsExportGetCompressionQuality(void);
void* GraphicsExportGetDefaultFileNameExtension(void);
void* GraphicsExportGetDefaultFileTypeAndCreator(void);
void* GraphicsExportGetDepth(void);
void* GraphicsExportGetDontRecompress(void);
void* GraphicsExportGetExifEnabled(void);
void* GraphicsExportGetFlags(void);
void* GraphicsExportGetInputCGBitmapContext(void);
void* GraphicsExportGetInputCGImage(void);
void* GraphicsExportGetInputDataReference(void);
void* GraphicsExportGetInputDataSize(void);
void* GraphicsExportGetInputFile(void);
void* GraphicsExportGetInputGWorld(void);
void* GraphicsExportGetInputGraphicsImporter(void);
void* GraphicsExportGetInputHandle(void);
void* GraphicsExportGetInputImageDepth(void);
void* GraphicsExportGetInputImageDescription(void);
void* GraphicsExportGetInputImageDimensions(void);
void* GraphicsExportGetInputOffsetAndLimit(void);
void* GraphicsExportGetInputPicture(void);
void* GraphicsExportGetInputPixmap(void);
void* GraphicsExportGetInputPtr(void);
void* GraphicsExportGetInterlaceStyle(void);
void* GraphicsExportGetMIMETypeList(void);
void* GraphicsExportGetMetaData(void);
void* GraphicsExportGetOutputDataReference(void);
void* GraphicsExportGetOutputFile(void);
void* GraphicsExportGetOutputFileTypeAndCreator(void);
void* GraphicsExportGetOutputHandle(void);
void* GraphicsExportGetOutputMark(void);
void* GraphicsExportGetOutputOffsetAndMaxSize(void);
void* GraphicsExportGetProgressProc(void);
void* GraphicsExportGetResolution(void);
void* GraphicsExportGetSettingsAsAtomContainer(void);
void* GraphicsExportGetSettingsAsText(void);
void* GraphicsExportGetTargetDataSize(void);
void* GraphicsExportGetThumbnailEnabled(void);
void* GraphicsExportMayExporterReadInputData(void);
void* GraphicsExportReadInputData(void);
void* GraphicsExportReadOutputData(void);
void* GraphicsExportRequestSettings(void);
void* GraphicsExportSetColorSyncProfile(void);
void* GraphicsExportSetColorTable(void);
void* GraphicsExportSetCompressionMethod(void);
void* GraphicsExportSetCompressionQuality(void);
void* GraphicsExportSetDepth(void);
void* GraphicsExportSetDontRecompress(void);
void* GraphicsExportSetExifEnabled(void);
void* GraphicsExportSetFlags(void);
void* GraphicsExportSetInputCGBitmapContext(void);
void* GraphicsExportSetInputCGImage(void);
void* GraphicsExportSetInputDataReference(void);
void* GraphicsExportSetInputFile(void);
void* GraphicsExportSetInputGWorld(void);
void* GraphicsExportSetInputGraphicsImporter(void);
void* GraphicsExportSetInputHandle(void);
void* GraphicsExportSetInputOffsetAndLimit(void);
void* GraphicsExportSetInputPicture(void);
void* GraphicsExportSetInputPixmap(void);
void* GraphicsExportSetInputPtr(void);
void* GraphicsExportSetInterlaceStyle(void);
void* GraphicsExportSetMetaData(void);
void* GraphicsExportSetOutputDataReference(void);
void* GraphicsExportSetOutputFile(void);
void* GraphicsExportSetOutputFileTypeAndCreator(void);
void* GraphicsExportSetOutputHandle(void);
void* GraphicsExportSetOutputMark(void);
void* GraphicsExportSetOutputOffsetAndMaxSize(void);
void* GraphicsExportSetProgressProc(void);
void* GraphicsExportSetResolution(void);
void* GraphicsExportSetSettingsFromAtomContainer(void);
void* GraphicsExportSetTargetDataSize(void);
void* GraphicsExportSetThumbnailEnabled(void);
void* GraphicsExportWriteOutputData(void);
void* GraphicsImageImportGetSequenceEnabled(void);
void* GraphicsImageImportSetSequenceEnabled(void);
void* GraphicsImportCreateCGImage(void);
void* GraphicsImportDoExportImageFileDialog(void);
void* GraphicsImportDoExportImageFileToDataRefDialog(void);
void* GraphicsImportDoesDrawAllPixels(void);
void* GraphicsImportExportImageFile(void);
void* GraphicsImportExportImageFileToDataRef(void);
void* GraphicsImportGetAliasedDataReference(void);
void* GraphicsImportGetAsPicture(void);
void* GraphicsImportGetBaseDataOffsetAndSize64(void);
void* GraphicsImportGetClip(void);
void* GraphicsImportGetColorSyncProfile(void);
void* GraphicsImportGetDataFile(void);
void* GraphicsImportGetDataOffsetAndSize(void);
void* GraphicsImportGetDataOffsetAndSize64(void);
void* GraphicsImportGetDataReferenceOffsetAndLimit(void);
void* GraphicsImportGetDataReferenceOffsetAndLimit64(void);
void* GraphicsImportGetDefaultClip(void);
void* GraphicsImportGetDefaultGraphicsMode(void);
void* GraphicsImportGetDefaultMatrix(void);
void* GraphicsImportGetDefaultSourceRect(void);
void* GraphicsImportGetDestRect(void);
void* GraphicsImportGetDestinationColorSyncProfileRef(void);
void* GraphicsImportGetExportImageTypeList(void);
void* GraphicsImportGetExportSettingsAsAtomContainer(void);
void* GraphicsImportGetFlags(void);
void* GraphicsImportGetGenericColorSyncProfile(void);
void* GraphicsImportGetGraphicsMode(void);
void* GraphicsImportGetImageCount(void);
void* GraphicsImportGetImageIndex(void);
void* GraphicsImportGetMIMETypeList(void);
void* GraphicsImportGetMetaData(void);
void* GraphicsImportGetOverrideSourceColorSyncProfileRef(void);
void* GraphicsImportGetPlaybackTimeHints(void);
void* GraphicsImportGetProgressProc(void);
void* GraphicsImportGetReturnGenericColorSyncProfile(void);
void* GraphicsImportGetSourceRect(void);
void* GraphicsImportReadData(void);
void* GraphicsImportReadData64(void);
void* GraphicsImportSaveAsPicture(void);
void* GraphicsImportSaveAsPictureToDataRef(void);
void* GraphicsImportSaveAsQuickTimeImageFile(void);
void* GraphicsImportSaveAsQuickTimeImageFileToDataRef(void);
void* GraphicsImportSetClip(void);
void* GraphicsImportSetDataReferenceOffsetAndLimit(void);
void* GraphicsImportSetDataReferenceOffsetAndLimit64(void);
void* GraphicsImportSetDestRect(void);
void* GraphicsImportSetDestinationColorSyncProfileRef(void);
void* GraphicsImportSetExportSettingsFromAtomContainer(void);
void* GraphicsImportSetFlags(void);
void* GraphicsImportSetGraphicsMode(void);
void* GraphicsImportSetImageIndex(void);
void* GraphicsImportSetImageIndexToThumbnail(void);
void* GraphicsImportSetOverrideSourceColorSyncProfileRef(void);
void* GraphicsImportSetPlaybackTimeHints(void);
void* GraphicsImportSetProgressProc(void);
void* GraphicsImportSetReturnGenericColorSyncProfile(void);
void* GraphicsImportSetSourceRect(void);
void* GraphicsImportValidate(void);
void* GraphicsImportWillUseColorMatching(void);
void* HIMovieViewChangeAttributes(void);
void* HIMovieViewCreate(void);
void* HIMovieViewGetAttributes(void);
void* HIMovieViewGetControllerBarSize(void);
void* HIMovieViewGetMovie(void);
void* HIMovieViewGetMovieController(void);
void* HIMovieViewPause(void);
void* HIMovieViewPlay(void);
void* HIMovieViewRegister(void);
void* HIMovieViewSetMovie(void);
void* HIMovieViewUnregister(void);
void* HasMovieChanged(void);
void* HitTestDSequenceData(void);
void* ICMCheckColorSyncProfileColorSpace(void);
void* ICMCompressionFrameOptionsCreate(void);
void* ICMCompressionFrameOptionsCreateCopy(void);
void* ICMCompressionFrameOptionsGetForceKeyFrame(void);
void* ICMCompressionFrameOptionsGetFrameType(void);
void* ICMCompressionFrameOptionsGetProperty(void);
void* ICMCompressionFrameOptionsGetPropertyInfo(void);
void* ICMCompressionFrameOptionsGetTypeID(void);
void* ICMCompressionFrameOptionsRelease(void);
void* ICMCompressionFrameOptionsRetain(void);
void* ICMCompressionFrameOptionsSetForceKeyFrame(void);
void* ICMCompressionFrameOptionsSetFrameType(void);
void* ICMCompressionFrameOptionsSetProperty(void);
void* ICMCompressionSessionBeginPass(void);
void* ICMCompressionSessionCompleteFrames(void);
void* ICMCompressionSessionCreate(void);
void* ICMCompressionSessionEncodeFrame(void);
void* ICMCompressionSessionEndPass(void);
void* ICMCompressionSessionGetImageDescription(void);
void* ICMCompressionSessionGetPixelBufferPool(void);
void* ICMCompressionSessionGetProperty(void);
void* ICMCompressionSessionGetPropertyInfo(void);
void* ICMCompressionSessionGetTimeScale(void);
void* ICMCompressionSessionGetTypeID(void);
void* ICMCompressionSessionOptionsCreate(void);
void* ICMCompressionSessionOptionsCreateCopy(void);
void* ICMCompressionSessionOptionsGetAllowFrameReordering(void);
void* ICMCompressionSessionOptionsGetAllowFrameTimeChanges(void);
void* ICMCompressionSessionOptionsGetAllowTemporalCompression(void);
void* ICMCompressionSessionOptionsGetDurationsNeeded(void);
void* ICMCompressionSessionOptionsGetMaxKeyFrameInterval(void);
void* ICMCompressionSessionOptionsGetProperty(void);
void* ICMCompressionSessionOptionsGetPropertyInfo(void);
void* ICMCompressionSessionOptionsGetTypeID(void);
void* ICMCompressionSessionOptionsRelease(void);
void* ICMCompressionSessionOptionsRetain(void);
void* ICMCompressionSessionOptionsSetAllowFrameReordering(void);
void* ICMCompressionSessionOptionsSetAllowFrameTimeChanges(void);
void* ICMCompressionSessionOptionsSetAllowTemporalCompression(void);
void* ICMCompressionSessionOptionsSetDurationsNeeded(void);
void* ICMCompressionSessionOptionsSetMaxKeyFrameInterval(void);
void* ICMCompressionSessionOptionsSetProperty(void);
void* ICMCompressionSessionProcessBetweenPasses(void);
void* ICMCompressionSessionRelease(void);
void* ICMCompressionSessionRetain(void);
void* ICMCompressionSessionSetProperty(void);
void* ICMCompressionSessionSmash(void);
void* ICMCompressionSessionSupportsMultiPassEncoding(void);
void* ICMCompressorSessionDropFrame(void);
void* ICMCompressorSessionEmitEncodedFrame(void);
void* ICMCompressorSourceFrameDetachPixelBuffer(void);
void* ICMCompressorSourceFrameGetDisplayNumber(void);
void* ICMCompressorSourceFrameGetDisplayTimeStampAndDuration(void);
void* ICMCompressorSourceFrameGetFrameOptions(void);
void* ICMCompressorSourceFrameGetPixelBuffer(void);
void* ICMCompressorSourceFrameGetTypeID(void);
void* ICMCompressorSourceFrameRelease(void);
void* ICMCompressorSourceFrameRetain(void);
void* ICMCopyFromPixelBufferToPixelBufferWithHelper(void);
void* ICMCreateCVPixelBufferForImageData(void);
void* ICMCreatePixelConversionHelper(void);
void* ICMCreateUsablePixelBufferAttributes(void);
void* ICMDecompressComplete(void);
void* ICMDecompressCompleteS(void);
void* ICMDecompressCompleteWithBuffer(void);
void* ICMDecompressionFrameOptionsCreate(void);
void* ICMDecompressionFrameOptionsCreateCopy(void);
void* ICMDecompressionFrameOptionsCreateForSession(void);
void* ICMDecompressionFrameOptionsGetProperty(void);
void* ICMDecompressionFrameOptionsGetPropertyInfo(void);
void* ICMDecompressionFrameOptionsGetTypeID(void);
void* ICMDecompressionFrameOptionsRelease(void);
void* ICMDecompressionFrameOptionsRetain(void);
void* ICMDecompressionFrameOptionsSetProperty(void);
void* ICMDecompressionSessionCreate(void);
void* ICMDecompressionSessionCreateForVisualContext(void);
void* ICMDecompressionSessionCreateForVisualContextWithoutConnecting(void);
void* ICMDecompressionSessionDecodeFrame(void);
void* ICMDecompressionSessionFlush(void);
void* ICMDecompressionSessionGetProperty(void);
void* ICMDecompressionSessionGetPropertyInfo(void);
void* ICMDecompressionSessionGetTypeID(void);
void* ICMDecompressionSessionOptionsCreate(void);
void* ICMDecompressionSessionOptionsCreateCopy(void);
void* ICMDecompressionSessionOptionsGetProperty(void);
void* ICMDecompressionSessionOptionsGetPropertyInfo(void);
void* ICMDecompressionSessionOptionsGetTypeID(void);
void* ICMDecompressionSessionOptionsRelease(void);
void* ICMDecompressionSessionOptionsRetain(void);
void* ICMDecompressionSessionOptionsSetProperty(void);
void* ICMDecompressionSessionQueueEmptyFrame(void);
void* ICMDecompressionSessionRelease(void);
void* ICMDecompressionSessionRetain(void);
void* ICMDecompressionSessionSendPixelBuffer(void);
void* ICMDecompressionSessionSetNonScheduledDisplayDirection(void);
void* ICMDecompressionSessionSetNonScheduledDisplayTime(void);
void* ICMDecompressionSessionSetProperty(void);
void* ICMDecompressionSessionSwitchOffVisualContext(void);
void* ICMDecompressionSessionSwitchOnVisualContext(void);
void* ICMEncodedFrameCreateMutable(void);
void* ICMEncodedFrameGetBufferSize(void);
void* ICMEncodedFrameGetDataPtr(void);
void* ICMEncodedFrameGetDataSize(void);
void* ICMEncodedFrameGetDecodeDuration(void);
void* ICMEncodedFrameGetDecodeNumber(void);
void* ICMEncodedFrameGetDecodeTimeStamp(void);
void* ICMEncodedFrameGetDisplayDuration(void);
void* ICMEncodedFrameGetDisplayNumber(void);
void* ICMEncodedFrameGetDisplayOffset(void);
void* ICMEncodedFrameGetDisplayTimeStamp(void);
void* ICMEncodedFrameGetFrameType(void);
void* ICMEncodedFrameGetImageDescription(void);
void* ICMEncodedFrameGetMediaSampleFlags(void);
void* ICMEncodedFrameGetSimilarity(void);
void* ICMEncodedFrameGetSourceFrameRefCon(void);
void* ICMEncodedFrameGetTimeScale(void);
void* ICMEncodedFrameGetTypeID(void);
void* ICMEncodedFrameGetValidTimeFlags(void);
void* ICMEncodedFrameRelease(void);
void* ICMEncodedFrameRetain(void);
void* ICMEncodedFrameSetDataSize(void);
void* ICMEncodedFrameSetDecodeDuration(void);
void* ICMEncodedFrameSetDecodeTimeStamp(void);
void* ICMEncodedFrameSetDisplayDuration(void);
void* ICMEncodedFrameSetDisplayTimeStamp(void);
void* ICMEncodedFrameSetFrameType(void);
void* ICMEncodedFrameSetMediaSampleFlags(void);
void* ICMEncodedFrameSetSimilarity(void);
void* ICMEncodedFrameSetValidTimeFlags(void);
void* ICMGetPixelFormatInfo(void);
void* ICMImageDescriptionGetProperty(void);
void* ICMImageDescriptionGetPropertyInfo(void);
void* ICMImageDescriptionSetProperty(void);
void* ICMInstallVideoDecodeTask(void);
void* ICMInstallVideoOutput(void);
void* ICMListWantedPixelFormats(void);
void* ICMMultiPassStorageCopyDataAtTimeStamp(void);
void* ICMMultiPassStorageCreateWithCallbacks(void);
void* ICMMultiPassStorageCreateWithTemporaryFile(void);
void* ICMMultiPassStorageGetTimeStamp(void);
void* ICMMultiPassStorageGetTypeID(void);
void* ICMMultiPassStorageRelease(void);
void* ICMMultiPassStorageRetain(void);
void* ICMMultiPassStorageSetDataAtTimeStamp(void);
void* ICMReleasePixelConversionHelper(void);
void* ICMRemoveVideoOutput(void);
void* ICMSequenceDataPtrHACK(void);
void* ICMSequenceGetChainMember(void);
void* ICMSequenceGetInfo(void);
void* ICMSequenceLockBits(void);
void* ICMSequenceSetInfo(void);
void* ICMSequenceUnlockBits(void);
void* ICMSetPixelFormatInfo(void);
void* ICMShieldSequenceCursor(void);
void* ICMUninstallVideoDecodeTask(void);
void* ICMUpdateImageDescriptionForCVPixelBuffer(void);
void* INIT_QuickTimeLib(void);
void* ITextAddString(void);
void* ITextGetString(void);
void* ITextRemoveString(void);
void* ImageCodecBandCompress(void);
void* ImageCodecBandDecompress(void);
void* ImageCodecBeginBand(void);
void* ImageCodecBeginPass(void);
void* ImageCodecBusy(void);
void* ImageCodecCancelTrigger(void);
void* ImageCodecChangeLastFrameDataPtrHACK(void);
void* ImageCodecCheckBufferAvailability(void);
void* ImageCodecCompleteFrame(void);
void* ImageCodecCopyExtendedFrameOptions(void);
void* ImageCodecCreateStandardParameterDialog(void);
void* ImageCodecDITLEvent(void);
void* ImageCodecDITLInstall(void);
void* ImageCodecDITLItem(void);
void* ImageCodecDITLRemove(void);
void* ImageCodecDITLValidateInput(void);
void* ImageCodecDataMonitorBeginBand(void);
void* ImageCodecDataMonitorEndBand(void);
void* ImageCodecDataMonitorInitialize(void);
void* ImageCodecDecodeBand(void);
void* ImageCodecDismissStandardParameterDialog(void);
void* ImageCodecDisplayExtraFrame(void);
void* ImageCodecDisposeExtendedFrameOptions(void);
void* ImageCodecDisposeImageGWorld(void);
void* ImageCodecDisposeMemory(void);
void* ImageCodecDrawBand(void);
void* ImageCodecDroppingFrame(void);
void* ImageCodecEffectBegin(void);
void* ImageCodecEffectCancel(void);
void* ImageCodecEffectConvertEffectSourceToFormat(void);
void* ImageCodecEffectDisposeSMPTEFrame(void);
void* ImageCodecEffectGetSpeed(void);
void* ImageCodecEffectPrepareSMPTEFrame(void);
void* ImageCodecEffectRenderFrame(void);
void* ImageCodecEffectRenderSMPTEFrame(void);
void* ImageCodecEffectSetup(void);
void* ImageCodecEncodeFrame(void);
void* ImageCodecEndBand(void);
void* ImageCodecEndPass(void);
void* ImageCodecExtendedFrameOptionsGetProperty(void);
void* ImageCodecExtendedFrameOptionsGetPropertyInfo(void);
void* ImageCodecExtendedFrameOptionsSetProperty(void);
void* ImageCodecExtractAndCombineFields(void);
void* ImageCodecFindAvailableBuffer(void);
void* ImageCodecFlush(void);
void* ImageCodecFlushFrame(void);
void* ImageCodecFlushFrameAtTime(void);
void* ImageCodecFrameNotDisplayable(void);
void* ImageCodecGetBaseMPWorkFunction(void);
void* ImageCodecGetCodecInfo(void);
void* ImageCodecGetCompressedImageSize(void);
void* ImageCodecGetCompressionTime(void);
void* ImageCodecGetDITLForSize(void);
void* ImageCodecGetDecompressLatency(void);
void* ImageCodecGetInterestingTime(void);
void* ImageCodecGetMaxCompressionSize(void);
void* ImageCodecGetMaxCompressionSizeWithSources(void);
void* ImageCodecGetNextDesiredSourceFrameDisplayTimes(void);
void* ImageCodecGetParameterList(void);
void* ImageCodecGetParameterListHandle(void);
void* ImageCodecGetPreferredChunkSizeAndAlignment(void);
void* ImageCodecGetSettings(void);
void* ImageCodecGetSettingsAsText(void);
void* ImageCodecGetSimilarity(void);
void* ImageCodecGetSourceDataGammaLevel(void);
void* ImageCodecHitTestData(void);
void* ImageCodecHitTestDataWithFlags(void);
void* ImageCodecInitialize(void);
void* ImageCodecIsImageDescriptionEquivalent(void);
void* ImageCodecIsStandardParameterDialogEvent(void);
void* ImageCodecLockBits(void);
void* ImageCodecMergeFloatingImageOntoWindow(void);
void* ImageCodecNewExtendedFrameOptions(void);
void* ImageCodecNewImageBufferMemory(void);
void* ImageCodecNewImageGWorld(void);
void* ImageCodecNewMemory(void);
void* ImageCodecPreCompress(void);
void* ImageCodecPreDecompress(void);
void* ImageCodecPreflight(void);
void* ImageCodecPrepareToCompressFrames(void);
void* ImageCodecProcessBetweenPasses(void);
void* ImageCodecQueueStarting(void);
void* ImageCodecQueueStopping(void);
void* ImageCodecRemoveFloatingImage(void);
void* ImageCodecRequestGammaLevel(void);
void* ImageCodecRequestSettings(void);
void* ImageCodecScheduleFrame(void);
void* ImageCodecSetDataMonitor(void);
void* ImageCodecSetSettings(void);
void* ImageCodecSetTimeBase(void);
void* ImageCodecSetTimeCode(void);
void* ImageCodecSourceChanged(void);
void* ImageCodecStandardParameterDialogDoAction(void);
void* ImageCodecTriggerExtraDecompress(void);
void* ImageCodecTrimImage(void);
void* ImageCodecUnlockBits(void);
void* ImageCodecValidateParameters(void);
void* ImageFieldSequenceBegin(void);
void* ImageFieldSequenceEnd(void);
void* ImageFieldSequenceExtractCombine(void);
void* ImageQueueVUEnqueue(void);
void* ImageQueueVUFlush(void);
void* ImageTranscodeDisposeFrameData(void);
void* ImageTranscodeFrame(void);
void* ImageTranscodeSequenceBegin(void);
void* ImageTranscodeSequenceEnd(void);
void* ImageTranscoderBeginSequence(void);
void* ImageTranscoderConvert(void);
void* ImageTranscoderDisposeData(void);
void* ImageTranscoderEndSequence(void);
void* InetDataHGetHTTPResponseHeaders(void);
void* InetDataHSetHTTPRequestHeaders(void);
void* InitializeQTS(void);
void* InsertEmptyMovieSegment(void);
#if !__LP64__
OSErr InsertEmptyTrackSegment(Track track, TimeValue dstIn, TimeValue dstDuration);
#else
void* InsertEmptyTrackSegment(void);
void* InsertMediaIntoTrack(void);
#endif
void* InsertMovieSegment(void);
void* InsertTrackSegment(void);
void* InstallActionGetInfo(void);
void* InstallActionInit(void);
void* InstallActionInstall(void);
void* InstallActionPostInstall(void);
void* InstallActionPreInstall(void);
void* InstallActionSetInfo(void);
void* InstallActionUninstall(void);
void* InstrumentCloseComponentResFile(void);
void* InstrumentGetComponentRefCon(void);
void* InstrumentGetInfo(void);
void* InstrumentGetInst(void);
void* InstrumentGetSynthesizerType(void);
void* InstrumentInitialize(void);
void* InstrumentOpenComponentResFile(void);
void* InstrumentSetComponentRefCon(void);
void* InvalidateMovieRegion(void);
void* InvalidateSprite(void);
void* InvalidateSpriteWorld(void);
void* InverseMatrix(void);
void* InvokeActionsUPP(void);
void* InvokeBlitterUPP(void);
void* InvokeCDataHandlerUPP(void);
void* InvokeCGNotificationUPP(void);
void* InvokeCancelledDataUPP(void);
void* InvokeCharDataHandlerUPP(void);
void* InvokeCommentHandlerUPP(void);
void* InvokeDataHCompletionUPP(void);
void* InvokeDoMCActionUPP(void);
void* InvokeEndDocumentHandlerUPP(void);
void* InvokeEndElementHandlerUPP(void);
void* InvokeEraseUPP(void);
void* InvokeExitToShellUPP(void);
void* InvokeForEachMediaUPP(void);
void* InvokeForEachTrackUPP(void);
void* InvokeGetAtomLeafUPP(void);
void* InvokeGetMoreMovieDataUPP(void);
void* InvokeGetMovieUPP(void);
void* InvokeICMAlignmentUPP(void);
void* InvokeICMCompletionUPP(void);
void* InvokeICMConvertDataFormatUPP(void);
void* InvokeICMCursorShieldedUPP(void);
void* InvokeICMDataUPP(void);
void* InvokeICMFlushUPP(void);
void* InvokeICMMemoryDisposedUPP(void);
void* InvokeICMProgressUPP(void);
void* InvokeImageCodecDrawBandCompleteUPP(void);
void* InvokeImageCodecMPDrawBandUPP(void);
void* InvokeImageCodecTimeTriggerUPP(void);
void* InvokeMCActionFilterUPP(void);
void* InvokeMCActionFilterWithRefConUPP(void);
void* InvokeMCActionNotificationUPP(void);
void* InvokeMovieDrawingCompleteUPP(void);
void* InvokeMovieExecuteWiredActionsUPP(void);
void* InvokeMovieExportGetDataUPP(void);
void* InvokeMovieExportGetPropertyUPP(void);
void* InvokeMovieExportStageReachedCallbackUPP(void);
void* InvokeMoviePrePrerollCompleteUPP(void);
void* InvokeMoviePreviewCallOutUPP(void);
void* InvokeMovieProgressUPP(void);
void* InvokeMovieRgnCoverUPP(void);
void* InvokeMoviesErrorUPP(void);
void* InvokeMusicMIDIReadHookUPP(void);
void* InvokeMusicMIDISendUPP(void);
void* InvokeMusicOfflineDataUPP(void);
void* InvokePBOpenUPP(void);
void* InvokePrePrerollCompleteUPP(void);
void* InvokePreprocessInstructionHandlerUPP(void);
void* InvokePutNeedRoomUPP(void);
void* InvokePutPatchLongUPP(void);
void* InvokeQDPixUPP(void);
void* InvokeQTAllDataDoneCompleteUPP(void);
void* InvokeQTAllocatorAllocateUPP(void);
void* InvokeQTAllocatorDisposeAllocatorUPP(void);
void* InvokeQTAllocatorFreeUPP(void);
void* InvokeQTAllocatorReallocateUPP(void);
void* InvokeQTBandwidthNotificationUPP(void);
#if __LP64__
void* InvokeQTCallBackUPP(void);
#endif
void* InvokeQTComponentPropertyListenerFilterUPP(void);
void* InvokeQTComponentPropertyListenerUPP(void);
void* InvokeQTDRMPrivAPICallBackUPP(void);
void* InvokeQTDataDoneCompleteUPP(void);
void* InvokeQTDataStashValueDisposeUPP(void);
void* InvokeQTEffectListFilterUPP(void);
void* InvokeQTFlattenCallBackUPP(void);
void* InvokeQTGenerateHashValueUPP(void);
void* InvokeQTHashKeysAreEqualUPP(void);
void* InvokeQTMemPoolCallBackUPP(void);
void* InvokeQTMessageDispatchUPP(void);
void* InvokeQTMissingSoftwareCallbackUPP(void);
void* InvokeQTMoviePropertyListenerUPP(void);
void* InvokeQTMovieStatusPropertyListenerUPP(void);
void* InvokeQTNextTaskNeededSoonerCallbackUPP(void);
void* InvokeQTProcessPropertyListenerUPP(void);
void* InvokeQTReleaseKeyAndValueUPP(void);
void* InvokeQTRetainKeyAndValueUPP(void);
void* InvokeQTSDataDispatchFilterUPP(void);
void* InvokeQTSDialogSettingsUPP(void);
void* InvokeQTSModalFilterUPP(void);
void* InvokeQTSNotificationUPP(void);
void* InvokeQTSPanelFilterUPP(void);
void* InvokeQTSSourcerDataReleaseUPP(void);
void* InvokeQTSStreamModuleUPP(void);
void* InvokeQTSTrackHinterProgressUPP(void);
void* InvokeQTSyncTaskUPP(void);
void* InvokeQTTrackPropertyListenerUPP(void);
void* InvokeQTUpdateMovieProfileCallbackUPP(void);
void* InvokeQTUpdateTrackProfileCallbackUPP(void);
void* InvokeQTVRBackBufferImagingUPP(void);
void* InvokeQTVREnteringNodeUPP(void);
void* InvokeQTVRImagingCompleteUPP(void);
void* InvokeQTVRInterceptUPP(void);
void* InvokeQTVRLeavingNodeUPP(void);
void* InvokeQTVRMouseOverHotSpotUPP(void);
void* InvokeQTWorkContextDataReleaseUPP(void);
void* InvokeRTPMPDataReleaseUPP(void);
void* InvokeRTPPBCallbackUPP(void);
void* InvokeSCModalFilterUPP(void);
void* InvokeSCModalHookUPP(void);
void* InvokeSFModalFilterUPP(void);
void* InvokeSGAddFrameBottleUPP(void);
void* InvokeSGCompressBottleUPP(void);
void* InvokeSGCompressCompleteBottleUPP(void);
void* InvokeSGDataUPP(void);
void* InvokeSGDisplayBottleUPP(void);
void* InvokeSGDisplayCompressBottleUPP(void);
void* InvokeSGGrabBottleUPP(void);
void* InvokeSGGrabCompleteBottleUPP(void);
void* InvokeSGGrabCompressCompleteBottleUPP(void);
void* InvokeSGModalFilterUPP(void);
void* InvokeSGTransferFrameBottleUPP(void);
void* InvokeSHChunkDataReleaseUPP(void);
void* InvokeSHNotificationUPP(void);
void* InvokeSHSendDataUPP(void);
void* InvokeSequenceFilterDataUPP(void);
void* InvokeStartDocumentHandlerUPP(void);
void* InvokeStartElementHandlerUPP(void);
void* InvokeStdPixUPP(void);
void* InvokeTextMediaUPP(void);
void* InvokeTrackTransferUPP(void);
#if __LP64__
void* InvokeTuneCallBackUPP(void);
void* InvokeTunePlayCallBackUPP(void);
#endif
void* InvokeTweenerDataUPP(void);
void* InvokeUpdaterAppHandleMenuEventUPP(void);
void* InvokeUseThisTrackForTimeTableUPP(void);
void* InvokeVdigIntUPP(void);
void* InvokeYUVPtrsUPP(void);
Boolean IsMovieDone(Movie theMovie);
void* IsQuickTimeRegistered(void);
void* IsQuickTimeVersionRegistered(void);
void* IsScrapMovie(void);
void* LoadMediaIntoRam(void);
void* LoadTrackIntoRam(void);
void* LockRemapTable(void);
#if __LP64__
void* MCActivate(void);
#endif
void* MCAddMovieSegment(void);
void* MCAdjustCursor(void);
void* MCClear(void);
#if __LP64__
void* MCClick(void);
#endif
void* MCCopy(void);
void* MCCountMovies(void);
void* MCCut(void);
#if __LP64__
void* MCDoAction(void);
void* MCDraw(void);
#endif
void* MCDrawBadge(void);
void* MCDrawControllerWithCGContext(void);
#if __LP64__
void* MCEnableEditing(void);
#endif
void* MCGetClip(void);
#if __LP64__
void* MCGetControllerBoundsRect(void);
void* MCGetControllerBoundsRgn(void);
void* MCGetControllerInfo(void);
void* MCGetControllerPort(void);
#endif
#if __LP64__
void* MCGetCurrentTime(void);
#endif
void* MCGetDoActionsProc(void);
#if __LP64__
void* MCGetIndMovie(void);
#endif
void* MCGetInterfaceElement(void);
void* MCGetMenuString(void);
#if __LP64__
void* MCGetVisible(void);
void* MCGetWindowRgn(void);
#endif
void* MCHandleEvent(void);
#if __LP64__
void* MCIdle(void);
#endif
void* MCInvalidate(void);
#if __LP64__
void* MCIsControllerAttached(void);
void* MCIsEditingEnabled(void);
void* MCIsPlayerEvent(void);
void* MCKey(void);
void* MCMovieChanged(void);
#endif
#if __LP64__
void* MCNewAttachedController(void);
#endif
void* MCNewControllerFromFile(void);
void* MCPaste(void);
#if __LP64__
void* MCPositionController(void);
#endif
void* MCPtInController(void);
void* MCRemoveAMovie(void);
void* MCRemoveAllMovies(void);
#if __LP64__
void* MCRemoveMovie(void);
void* MCSetActionFilter(void);
void* MCSetActionFilterWithRefCon(void);
#endif
void* MCSetBadgePict(void);
#if __LP64__
void* MCSetClip(void);
#else
ComponentResult MCSetClip(MovieController mc, RgnHandle theClip, RgnHandle movieClip);
#endif
#if __LP64__
void* MCSetControllerAttached(void);
void* MCSetControllerBoundsRect(void);
#endif
void* MCSetControllerCapabilities(void);
void* MCSetControllerNeedsDisplayCallback(void);
#if __LP64__
void* MCSetControllerPort(void);
#endif
void* MCSetDuration(void);
void* MCSetIdleManager(void);
void* MCSetMouseStateCallback(void);
#if __LP64__
void* MCSetMovie(void);
#endif
void* MCSetUpEditMenu(void);
void* MCSetViewTranslationCallback(void);
#if __LP64__
void* MCSetVisible(void);
#endif
void* MCTranslatePointInView(void);
void* MCTrimMovieSegment(void);
void* MCUndo(void);
void* MIDIImportGetSettings(void);
void* MIDIImportSetSettings(void);
void* MIMEPrefsUpdaterAddMIMEType(void);
void* MIMEPrefsUpdaterAddProtocol(void);
void* MIMEPrefsUpdaterAddScheme(void);
void* MIMEPrefsUpdaterBeginMIMEUpdate(void);
void* MIMEPrefsUpdaterEndMIMEUpdate(void);
void* MIMEPrefsUpdaterGetInfo(void);
void* MIMEPrefsUpdaterSetInfo(void);
void* MPHelperEncapsulateMPWorkFunctionInMPTask(void);
void* MPHelperGetComponentMPWorkFunction(void);
void* MPHelperSetTaskName(void);
void* MPHelperSetTaskWeight(void);
void* MacUnicodeConvertUnicodePtrToTEHandle(void);
void* MakeFilePreview(void);
void* MakeImageDescriptionForEffect(void);
void* MakeImageDescriptionForPixMap(void);
void* MakeMediaTimeTable(void);
void* MakeRemapTable(void);
void* MakeRoom(void);
void* MakeThumbnailFromPicture(void);
void* MakeThumbnailFromPictureFile(void);
void* MakeThumbnailFromPixMap(void);
void* MakeTrackTimeTable(void);
void* MapMatrix(void);
void* MaskBlitterCreateBuffer(void);
void* MaskBlitterDisposeBuffer(void);
void* MaskBlitterGetPixMap(void);
void* MaskBlitterUseBuffer(void);
void* MatteBlitterCreateBuffer(void);
void* MatteBlitterDisposeBuffer(void);
void* MatteBlitterGetPixMap(void);
void* MatteBlitterSetAlphaFuzz(void);
void* MatteBlitterSetAlphaOffset(void);
void* MatteBlitterUseBuffer(void);
void* Media3DGetCameraAngleAspect(void);
void* Media3DGetCameraData(void);
void* Media3DGetCameraRange(void);
void* Media3DGetCurrentGroup(void);
void* Media3DGetMasterMatrix(void);
void* Media3DGetNamedObjectList(void);
void* Media3DGetRendererList(void);
void* Media3DGetViewObject(void);
void* Media3DRotateNamedObjectTo(void);
void* Media3DScaleNamedObjectTo(void);
void* Media3DSetCameraAngleAspect(void);
void* Media3DSetCameraData(void);
void* Media3DSetCameraRange(void);
void* Media3DSetMasterMatrix(void);
void* Media3DTranslateNamedObjectTo(void);
void* MediaAddDataRefBlob(void);
void* MediaAddSample(void);
void* MediaAddSampleB(void);
void* MediaAddSampleReference(void);
void* MediaAddSampleReferences(void);
void* MediaAddSampleReferencesS(void);
void* MediaAddSampleTable(void);
void* MediaBeginEdits(void);
void* MediaCCBlowChunks(void);
void* MediaCCBlowPurgeableChunks(void);
void* MediaCCDisposeChunkCache(void);
void* MediaCCEmptyChunkCachePool(void);
void* MediaCCEmptyChunkH(void);
void* MediaCCGetChunkCacheHandle(void);
void* MediaCCGetChunkDataH(void);
void* MediaCCGetMasterChunkCacheHandle(void);
void* MediaCCIncreaseChunkCache(void);
void* MediaCCLockNLoadChunks(void);
void* MediaCCNewChunkCache(void);
void* MediaCCOKtoUsePools(void);
void* MediaCCPrefetchChunkDataH(void);
void* MediaCCPurgeChunkH(void);
void* MediaCCReleaseAndForgetChunkH(void);
void* MediaCCReleaseChunkH(void);
void* MediaCCSetChunkHeaderSize(void);
void* MediaCCUnlockChunkH(void);
void* MediaCCUseChunkCache(void);
void* MediaCCUseDataComponent(void);
void* MediaChangeDataHandler(void);
void* MediaChangedNonPrimarySource(void);
void* MediaClipChanged(void);
void* MediaCloneDataRefContainer(void);
void* MediaCloneMedia(void);
void* MediaCompare(void);
void* MediaCompareDataRefBlob(void);
void* MediaCompareForCopy(void);
void* MediaContainsDisplayOffsets(void);
void* MediaCopyAudioOutputDeviceUID(void);
void* MediaCopyMutableSampleTable(void);
void* MediaCopySettingsFromComponent(void);
void* MediaCurrentMediaQueuedData(void);
void* MediaDecodeTimeToSampleNum(void);
void* MediaDimensionChanged(void);
void* MediaDisplayTimeToSampleNum(void);
void* MediaDisposeMediaStateCache(void);
void* MediaDisposeTargetRefCon(void);
void* MediaDoIdleActions(void);
void* MediaEmptyAllPurgeableChunks(void);
void* MediaEmptySampleCache(void);
void* MediaEnable(void);
void* MediaEndEdits(void);
void* MediaEnterEmptyEdit(void);
void* MediaFindFirstKeySampleTime(void);
void* MediaFixSampleDescription(void);
void* MediaFlushNonPrimarySourceData(void);
void* MediaForceUpdate(void);
void* MediaGGetAudioContext(void);
void* MediaGGetIdleManager(void);
void* MediaGGetLatency(void);
void* MediaGGetStatus(void);
void* MediaGGetVisualContext(void);
void* MediaGSetActiveSegment(void);
void* MediaGSetIdleManager(void);
void* MediaGSetParentAudioContext(void);
void* MediaGSetVisualContext(void);
void* MediaGSetVolume(void);
void* MediaGWorldChanged(void);
void* MediaGenerateApertureModeDimensions(void);
void* MediaGetActionsForQTEvent(void);
void* MediaGetApertureModeClipRectForSampleDescriptionIndex(void);
void* MediaGetApertureModeMatrixForSampleDescriptionIndex(void);
void* MediaGetAudioContext(void);
void* MediaGetChunkManagementFlags(void);
void* MediaGetClock(void);
void* MediaGetCurrentSampleTrackTime(void);
void* MediaGetCustomMediaAtom(void);
void* MediaGetCustomMediaHeaderType(void);
void* MediaGetDataHandler(void);
void* MediaGetDataHandlerDescription(void);
void* MediaGetDataRefBlob(void);
void* MediaGetDataRefBlobCount(void);
void* MediaGetDataSize(void);
void* MediaGetDataSize64(void);
void* MediaGetDecodeDataSize64(void);
void* MediaGetDisplayDataSize64(void);
void* MediaGetDrawingRgn(void);
void* MediaGetEffectiveSoundBalance(void);
void* MediaGetEffectiveVolume(void);
void* MediaGetErrorString(void);
void* MediaGetGraphicsMode(void);
void* MediaGetIdleManager(void);
void* MediaGetInvalidRegion(void);
void* MediaGetLatency(void);
void* MediaGetLoadState(void);
void* MediaGetMediaInfo(void);
void* MediaGetMediaInfoAtom(void);
void* MediaGetMediaInfoAtomList(void);
void* MediaGetMediaLoadState(void);
void* MediaGetMediaMatrix(void);
void* MediaGetMovieComplete(void);
void* MediaGetName(void);
void* MediaGetNextBoundsChange(void);
void* MediaGetNextSpatialChange(void);
void* MediaGetNextStepTime(void);
void* MediaGetOffscreenBufferSize(void);
void* MediaGetPlayBackAbility(void);
void* MediaGetPlayHints(void);
void* MediaGetPreRollTime(void);
void* MediaGetPreferredChunkSize(void);
void* MediaGetPrivateInfo(void);
void* MediaGetPropertyAtom(void);
void* MediaGetPublicInfo(void);
void* MediaGetPurgeableChunkMemoryAllowance(void);
void* MediaGetSample(void);
void* MediaGetSampleB(void);
void* MediaGetSampleBAsHandle(void);
void* MediaGetSampleCount(void);
void* MediaGetSampleDataPointer(void);
void* MediaGetSampleDescription(void);
void* MediaGetSampleDescriptionCount(void);
void* MediaGetSampleID(void);
void* MediaGetSampleReference(void);
void* MediaGetSampleReferencesS(void);
void* MediaGetSampleReferencesS64(void);
void* MediaGetScheduleAheadTime(void);
void* MediaGetShadowSync(void);
void* MediaGetSoundBalance(void);
void* MediaGetSoundBassAndTreble(void);
void* MediaGetSoundEqualizerBandLevels(void);
void* MediaGetSoundEqualizerBands(void);
void* MediaGetSoundLevelMeterInfo(void);
void* MediaGetSoundLevelMeteringEnabled(void);
void* MediaGetSoundOutputComponent(void);
void* MediaGetSrcRgn(void);
void* MediaGetSrcSpatialRgn(void);
void* MediaGetStatus(void);
void* MediaGetTrackOpaque(void);
void* MediaGetURLLink(void);
void* MediaGetUserPreferredCodecs(void);
void* MediaGetVideoParam(void);
void* MediaGetVisualContext(void);
void* MediaGrout(void);
void* MediaHandlerInit(void);
void* MediaHasCharacteristic(void);
void* MediaHitTestForTargetRefCon(void);
void* MediaHitTestTargetRefCon(void);
void* MediaIdle(void);
void* MediaInitialize(void);
void* MediaInvalidateRegion(void);
void* MediaIsDataRefOK(void);
void* MediaIsTrackOpaque(void);
void* MediaLoadIntoRam(void);
void* MediaLoadIntoRamComplete(void);
void* MediaMCIsPlayerEvent(void);
void* MediaMakeMediaTimeTable(void);
void* MediaMakeMediaTimeTable64(void);
void* MediaMakeMediaTimeTable64Priv(void);
void* MediaMakeMediaTimeTableOld(void);
void* MediaMakeMediaTimeTablePriv(void);
void* MediaMatrixChanged(void);
void* MediaMediaDecodeTimeToSampleNum(void);
void* MediaMediaDisplayTimeToSampleNum(void);
void* MediaMediaStateCacheMediaTimeToSampleNum(void);
void* MediaMediaTimeScaleChanged(void);
void* MediaMediaTimeToSampleNum(void);
void* MediaMovieDataRefChanged(void);
void* MediaMovieTimeScaleChanged(void);
void* MediaMoviesTask(void);
void* MediaNavigateTargetRefCon(void);
void* MediaNewMediaStateCache(void);
void* MediaNextInterestingTime(void);
void* MediaNextInterestingTime64(void);
void* MediaObsolete(void);
void* MediaPerformance(void);
void* MediaPrePrerollBegin(void);
void* MediaPrePrerollCancel(void);
void* MediaPreRoll(void);
void* MediaPreRollComplete(void);
void* MediaPreroll(void);
void* MediaPutCustomMediaAtom(void);
void* MediaPutMediaInfo(void);
void* MediaPutMediaInfoAtom(void);
void* MediaQueueNonPrimarySourceData(void);
void* MediaRateChanged(void);
void* MediaRefConGetProperty(void);
void* MediaRefConSetProperty(void);
void* MediaReferencesChanged(void);
void* MediaRefreshMediaStateCache(void);
void* MediaReleaseSampleDataPointer(void);
void* MediaResolveTargetRefCon(void);
void* MediaSTAddSampleDescription(void);
void* MediaSTAddSampleReference(void);
void* MediaSTAddSampleReferences64(void);
void* MediaSTAddSampleReferencesS64(void);
void* MediaSTAddSampleTable(void);
void* MediaSTAdjustSizeOfSamples(void);
void* MediaSTChunkNumToChunkInfo(void);
void* MediaSTCopyCachedSampleDataToBuffer(void);
void* MediaSTCopyMetaData(void);
void* MediaSTCopyMutableSampleTable(void);
void* MediaSTDecodeTimeToSampleNum(void);
void* MediaSTDisplayTimeRangeToContainedDisplayTimeRange(void);
void* MediaSTDisplayTimeRangeToCopyBoundaryDecodeTimeRange(void);
void* MediaSTDisplayTimeRangeToSampleNumRange(void);
void* MediaSTDisplayTimeToSampleNum(void);
void* MediaSTDisposeSampleTable(void);
void* MediaSTFindFirstKeySampleDecodeTime(void);
void* MediaSTFindFirstKeySampleDisplayTime(void);
void* MediaSTFindFirstKeySampleTime(void);
void* MediaSTFindPreviousCopyBoundarySampleDecodeTime(void);
void* MediaSTFindPreviousCopyBoundarySampleDisplayTime(void);
void* MediaSTGetCachedMinMaxOffsets(void);
void* MediaSTGetChunkDataHandler(void);
void* MediaSTGetChunkOffset64Size(void);
void* MediaSTGetChunkOffsetSize(void);
void* MediaSTGetMetaDataAssociation(void);
void* MediaSTGetMetaDataKeyAtIndex(void);
void* MediaSTGetMinMaxOffsets(void);
void* MediaSTGetNumChunks(void);
void* MediaSTGetQTListRootElement(void);
void* MediaSTGetSampleCount(void);
void* MediaSTGetSampleData(void);
void* MediaSTGetSampleDescription(void);
void* MediaSTGetSampleDescriptionCnt(void);
void* MediaSTGetSampleFlags(void);
void* MediaSTGetSampleQuanta(void);
void* MediaSTGetSampleQuantaAdjustment(void);
void* MediaSTGetSampleReference(void);
void* MediaSTGetSampleReferencesS64(void);
void* MediaSTGetSampleReusePolicy(void);
void* MediaSTGetSampleTableAtom(void);
void* MediaSTGetSizeOfSamples(void);
void* MediaSTGetSizeOfSamples64(void);
void* MediaSTGetTimeBoundaries(void);
void* MediaSTGetTimeBoundariesExtendedInfo(void);
void* MediaSTGrout(void);
void* MediaSTMaxSamplesBetweenKeyFrames(void);
void* MediaSTMediaTimeToSampleNum(void);
void* MediaSTNewSampleTable(void);
void* MediaSTNumPartialSyncSamples(void);
void* MediaSTNumSyncSamples(void);
void* MediaSTPreflightAddSampleTable(void);
void* MediaSTPrivateSampleTableGetSample(void);
void* MediaSTPutSampleTableAtom(void);
void* MediaSTSampleDescriptionB2N(void);
void* MediaSTSampleDescriptionN2B(void);
void* MediaSTSampleDescriptionValidate(void);
void* MediaSTSampleDescriptionValidateAndRepair(void);
void* MediaSTSampleNumRangeToDisplayTimeRange(void);
void* MediaSTSampleNumToChunkInfo(void);
void* MediaSTSampleNumToDecodeTime(void);
void* MediaSTSampleNumToDisplayTime(void);
void* MediaSTSampleNumToMediaTime(void);
void* MediaSTSampleNumToNextDescription(void);
void* MediaSTSampleNumToNextDisplayTime(void);
void* MediaSTSampleNumToPartialSyncSamples(void);
void* MediaSTSampleNumToShadowSyncs(void);
void* MediaSTSampleNumToSyncSamples(void);
void* MediaSTSampleTableGetChunkNum(void);
void* MediaSTSampleTableGetSampleInfo(void);
void* MediaSTSampleTableGetSampleNum(void);
void* MediaSTSampleTableSync(void);
void* MediaSTSeal(void);
void* MediaSTSetMetaDataAssociation(void);
void* MediaSTSetSampleDescription(void);
void* MediaSTUseSampleTable(void);
void* MediaSampleDescriptionB2N(void);
void* MediaSampleDescriptionChanged(void);
void* MediaSampleDescriptionN2B(void);
void* MediaSampleIDToSampleNumber(void);
void* MediaSampleNumToDecodeTime(void);
void* MediaSampleNumToDisplayTime(void);
void* MediaSampleNumToMediaTime(void);
void* MediaSetActionsCallback(void);
void* MediaSetActive(void);
void* MediaSetActiveSegment(void);
void* MediaSetAudioOutputDeviceUID(void);
void* MediaSetCacheMode(void);
void* MediaSetChunkCache(void);
void* MediaSetChunkManagementFlags(void);
void* MediaSetClip(void);
void* MediaSetDataCacheMode(void);
void* MediaSetDataHandler(void);
void* MediaSetDataRefBlob(void);
void* MediaSetDataRefBlobAttributes(void);
void* MediaSetDataRefContainer(void);
void* MediaSetDataScheduleMode(void);
void* MediaSetDidDrawCallback(void);
void* MediaSetDimensions(void);
void* MediaSetDoMCActionCallback(void);
void* MediaSetForceSrcCopyTransferMode(void);
void* MediaSetGWorld(void);
void* MediaSetGWorlds(void);
void* MediaSetGraphicsMode(void);
void* MediaSetHandlerCapabilities(void);
void* MediaSetHints(void);
void* MediaSetIdleManager(void);
void* MediaSetMatrix(void);
void* MediaSetMatteReference(void);
void* MediaSetMediaTimeScale(void);
void* MediaSetMovieTimeScale(void);
void* MediaSetNonPrimarySourceData(void);
void* MediaSetOffScreenBuffer(void);
void* MediaSetParentAudioContext(void);
void* MediaSetPlayHints(void);
void* MediaSetPreferredChunkSize(void);
void* MediaSetPrivateInfo(void);
void* MediaSetPropertyAtom(void);
void* MediaSetPublicInfo(void);
void* MediaSetPurgeableChunkMemoryAllowance(void);
void* MediaSetRate(void);
void* MediaSetSampleDescription(void);
void* MediaSetSampleID(void);
void* MediaSetSampleTable(void);
void* MediaSetScheduleMode(void);
void* MediaSetScreenLock(void);
void* MediaSetScrubMode(void);
void* MediaSetShadowSync(void);
void* MediaSetSoundBalance(void);
void* MediaSetSoundBassAndTreble(void);
void* MediaSetSoundEqualizerBands(void);
void* MediaSetSoundLevelMeteringEnabled(void);
void* MediaSetSoundLocalization(void);
void* MediaSetSoundLocalizationData(void);
void* MediaSetSoundOutputComponent(void);
void* MediaSetTrackApertureModeDimensionsUsingSampleDescription(void);
void* MediaSetTrackInputMapReference(void);
void* MediaSetUserPreferredCodecs(void);
void* MediaSetVideoParam(void);
void* MediaSetVisualContext(void);
void* MediaSetVolume(void);
void* MediaShowSample(void);
void* MediaSuspendResume(void);
void* MediaTargetRefConsEqual(void);
void* MediaTimeBaseChanged(void);
void* MediaTimeChanged(void);
#if __LP64__
void* MediaTimeToSampleNum(void);
#endif
void* MediaTrackEdited(void);
void* MediaTrackEditedAtTime(void);
void* MediaTrackInputMapChanged(void);
void* MediaTrackPropertyAtomChanged(void);
void* MediaTrackReferencesChanged(void);
void* MediaUnusued0(void);
void* MediaUpdateMovie(void);
void* MediaVideoOutputChanged(void);
void* MergeComponentInterfaceDictionaries(void);
void* MovieAudioExtractionBegin(void);
void* MovieAudioExtractionEnd(void);
void* MovieAudioExtractionFillBuffer(void);
void* MovieAudioExtractionGetProperty(void);
void* MovieAudioExtractionGetPropertyInfo(void);
void* MovieAudioExtractionSetProperty(void);
void* MovieExecuteWiredActions(void);
void* MovieExportAddDataSource(void);
void* MovieExportDisposeGetDataAndPropertiesProcs(void);
void* MovieExportDoUserDialog(void);
void* MovieExportFromProceduresToDataRef(void);
void* MovieExportGetAuxiliaryData(void);
void* MovieExportGetCreatorType(void);
void* MovieExportGetFileNameExtension(void);
void* MovieExportGetSettingsAsAtomContainer(void);
void* MovieExportGetSettingsAsDictionary(void);
void* MovieExportGetShortFileTypeString(void);
void* MovieExportGetSourceMediaType(void);
void* MovieExportNewGetDataAndPropertiesProcs(void);
void* MovieExportSetGetMoviePropertyProc(void);
void* MovieExportSetProgressProc(void);
void* MovieExportSetSampleDescription(void);
void* MovieExportSetSettingsFromAtomContainer(void);
void* MovieExportSetSettingsFromDictionary(void);
void* MovieExportToDataRef(void);
void* MovieExportToFile(void);
void* MovieExportToHandle(void);
void* MovieExportValidate(void);
void* MovieImportDataRef(void);
void* MovieImportDoUserDialog(void);
void* MovieImportDoUserDialogDataRef(void);
void* MovieImportEstimateCompletionTime(void);
void* MovieImportFile(void);
void* MovieImportGetAuxiliaryDataType(void);
void* MovieImportGetDestinationMediaType(void);
void* MovieImportGetDontBlock(void);
void* MovieImportGetFileType(void);
void* MovieImportGetLoadState(void);
void* MovieImportGetMIMETypeList(void);
void* MovieImportGetMaxLoadedTime(void);
void* MovieImportGetSampleDescription(void);
void* MovieImportGetSettingsAsAtomContainer(void);
void* MovieImportHandle(void);
void* MovieImportIdle(void);
void* MovieImportSetAuxiliaryData(void);
void* MovieImportSetChunkSize(void);
void* MovieImportSetDimensions(void);
void* MovieImportSetDontBlock(void);
void* MovieImportSetDuration(void);
void* MovieImportSetFromScrap(void);
void* MovieImportSetIdleManager(void);
void* MovieImportSetMediaDataRef(void);
void* MovieImportSetMediaFile(void);
void* MovieImportSetNewMovieFlags(void);
void* MovieImportSetOffsetAndLimit(void);
void* MovieImportSetOffsetAndLimit64(void);
void* MovieImportSetProgressProc(void);
void* MovieImportSetSampleDescription(void);
void* MovieImportSetSampleDuration(void);
void* MovieImportSetSettingsFromAtomContainer(void);
void* MovieImportValidate(void);
void* MovieImportValidateDataRef(void);
void* MovieMediaGetChildDoMCActionCallback(void);
void* MovieMediaGetChildMovieDataReference(void);
void* MovieMediaGetCurrentMovieProperty(void);
void* MovieMediaGetCurrentTrackProperty(void);
void* MovieMediaGetDoMCActionCallback(void);
void* MovieMediaGetMovie(void);
void* MovieMediaGetMovieController(void);
void* MovieMediaLoadChildMovieFromDataReference(void);
void* MovieMediaLoadChildMovieFromDataReferenceWithQTListParams(void);
void* MovieMediaRecompose(void);
void* MovieMediaSetChildMovieDataReference(void);
void* MovieSearchText(void);
void MoviesTask(Movie theMovie, long maxMilliSecToUse);
void* MusicDerivedCloseResFile(void);
void* MusicDerivedMIDISend(void);
void* MusicDerivedOpenResFile(void);
void* MusicDerivedSetInstrument(void);
void* MusicDerivedSetKnob(void);
void* MusicDerivedSetMIDI(void);
void* MusicDerivedSetPart(void);
void* MusicDerivedSetPartInstrumentNumber(void);
void* MusicDerivedStorePartInstrument(void);
void* MusicDeviceGetCollectionID(void);
void* MusicDeviceGetDLSInstrumentID(void);
void* MusicDeviceSetCollectionID(void);
void* MusicExportEvent(void);
void* MusicExportHeader(void);
void* MusicExportInitialize(void);
void* MusicExportTerminate(void);
void* MusicFindTone(void);
void* MusicGenericConfigure(void);
void* MusicGenericGetKnobList(void);
void* MusicGenericGetPart(void);
void* MusicGenericSetResourceNumbers(void);
void* MusicGetDescription(void);
void* MusicGetDeviceConnection(void);
void* MusicGetDrumKnobDescription(void);
void* MusicGetDrumKnobDescriptionObsolete(void);
void* MusicGetDrumNames(void);
void* MusicGetInfoText(void);
void* MusicGetInstrument(void);
void* MusicGetInstrumentAboutInfo(void);
void* MusicGetInstrumentInfo(void);
void* MusicGetInstrumentKnobDescription(void);
void* MusicGetInstrumentKnobDescriptionObsolete(void);
void* MusicGetInstrumentNames(void);
void* MusicGetKnob(void);
void* MusicGetKnobDescription(void);
void* MusicGetKnobDescriptionObsolete(void);
void* MusicGetKnobSettingStrings(void);
void* MusicGetMIDIPorts(void);
void* MusicGetMIDIProc(void);
void* MusicGetMasterTune(void);
void* MusicGetPart(void);
void* MusicGetPartAtomicInstrument(void);
void* MusicGetPartController(void);
void* MusicGetPartInstrumentNumber(void);
void* MusicGetPartKnob(void);
void* MusicGetPartName(void);
void* MusicGetProperty(void);
void* MusicGetTimingInfo(void);
void* MusicMediaGetIndexedTunePlayer(void);
void* MusicMediaGetPartCount(void);
void* MusicMediaGetPartInstrument(void);
void* MusicMediaGetPartMix(void);
void* MusicMediaSetPartInstrument(void);
void* MusicMediaSetPartMix(void);
void* MusicPlayNote(void);
void* MusicReceiveMIDI(void);
void* MusicResetPart(void);
void* MusicSendMIDI(void);
void* MusicSetInstrument(void);
void* MusicSetKnob(void);
void* MusicSetMIDIProc(void);
void* MusicSetMasterTune(void);
void* MusicSetOfflineTimeTo(void);
void* MusicSetPart(void);
void* MusicSetPartAtomicInstrument(void);
void* MusicSetPartController(void);
void* MusicSetPartInstrumentNumber(void);
void* MusicSetPartInstrumentNumberInterruptSafe(void);
void* MusicSetPartKnob(void);
void* MusicSetPartName(void);
void* MusicSetPartSoundLocalization(void);
void* MusicSetProperty(void);
void* MusicStartOffline(void);
void* MusicStorePartInstrument(void);
void* MusicTask(void);
void* MusicUseDeviceConnection(void);
void* NACopyrightDialog(void);
void* NADisengageNoteChannel(void);
#if __LP64__
void* NADisposeNoteChannel(void);
#endif
void* NAEngageNoteChannel(void);
void* NAFindNoteChannelTone(void);
#if __LP64__
void* NAGetController(void);
void* NAGetDefaultMIDIInput(void);
#endif
void* NAGetIndNoteChannel(void);
void* NAGetKnob(void);
void* NAGetMIDIPorts(void);
#if __LP64__
void* NAGetNoteChannelInfo(void);
#endif
void* NAGetNoteChannelState(void);
void* NAGetNoteRequest(void);
void* NAGetPreferredMusicDevice(void);
void* NAGetRegisteredMusicDevice(void);
void* NAGetStatusBlock(void);
void* NAILFindInstrument(void);
void* NAILGetInstrument(void);
void* NAILGetInstrumentCounts(void);
void* NAILGetInstrumentList(void);
void* NALoseDefaultMIDIInput(void);
#if __LP64__
void* NANewNoteChannel(void);
#endif
void* NANewNoteChannelFromAtomicInstrument(void);
void* NAPickArrangement(void);
void* NAPickEditInstrument(void);
#if __LP64__
void* NAPickInstrument(void);
void* NAPlayNote(void);
#endif
void* NAPlayNote2(void);
#if __LP64__
void* NAPrerollNoteChannel(void);
void* NARegisterMusicDevice(void);
void* NAResetNoteChannel(void);
#endif
void* NASaveMusicConfiguration(void);
void* NASendMIDI(void);
void* NASetAtomicInstrument(void);
#if __LP64__
void* NASetController(void);
#endif
void* NASetDefaultMIDIInput(void);
#if __LP64__
void* NASetInstrumentNumber(void);
#endif
void* NASetInstrumentNumberInterruptSafe(void);
void* NASetKnob(void);
void* NASetNoteChannelBalance(void);
void* NASetNoteChannelSoundLocalization(void);
void* NASetNoteChannelState(void);
#if __LP64__
void* NASetNoteChannelVolume(void);
#endif
void* NASetPreferredMusicDevice(void);
void* NASetSofter(void);
#if __LP64__
void* NAStuffToneDescription(void);
#endif
void* NATask(void);
void* NAUnregisterMusicDevice(void);
#if __LP64__
void* NAUnrollNoteChannel(void);
#endif
void* NAUseDefaultMIDIInput(void);
void* NetworkStatusGetCurrent(void);
void* NetworkStatusGetCurrentConnectionInfo(void);
void* NewActionsUPP(void);
void* NewBlitterUPP(void);
void* NewCDataHandlerUPP(void);
void* NewCGNotificationUPP(void);
#if __LP64__
void* NewCallBack(void);
#endif
void* NewCancelledDataUPP(void);
void* NewCharDataHandlerUPP(void);
void* NewCommentHandlerUPP(void);
void* NewCursorNotify(void);
void* NewDataHCompletionUPP(void);
void* NewDoMCActionUPP(void);
void* NewEndDocumentHandlerUPP(void);
void* NewEndElementHandlerUPP(void);
void* NewEraseUPP(void);
void* NewExitToShellUPP(void);
void* NewForEachMediaUPP(void);
void* NewForEachTrackUPP(void);
void* NewGetAtomLeafUPP(void);
void* NewGetMoreMovieDataUPP(void);
void* NewGetMovieUPP(void);
void* NewHandleSystemSafe(void);
void* NewICMAlignmentUPP(void);
void* NewICMCompletionUPP(void);
void* NewICMConvertDataFormatUPP(void);
void* NewICMCursorShieldedUPP(void);
void* NewICMDataUPP(void);
void* NewICMFlushUPP(void);
void* NewICMMemoryDisposedUPP(void);
void* NewICMProgressUPP(void);
void* NewImageCodecDrawBandCompleteUPP(void);
void* NewImageCodecMPDrawBandUPP(void);
void* NewImageCodecTimeTriggerUPP(void);
void* NewImageGWorld(void);
#if __LP64__
void* NewMCActionFilterUPP(void);
void* NewMCActionFilterWithRefConUPP(void);
#endif
void* NewMCActionNotificationUPP(void);
#if __LP64__
void* NewMovieController(void);
#endif
void* NewMovieDrawingCompleteUPP(void);
void* NewMovieEditState(void);
void* NewMovieExecuteWiredActionsUPP(void);
void* NewMovieExportGetDataUPP(void);
void* NewMovieExportGetPropertyUPP(void);
void* NewMovieExportStageReachedCallbackUPP(void);
void* NewMovieForDataRefFromHandle(void);
void* NewMovieFromDataFork(void);
void* NewMovieFromDataFork64(void);
#if __LP64__
void* NewMovieFromDataRef(void);
void* NewMovieFromFile(void);
#endif
#if __LP64__
void* NewMovieFromHandle(void);
#endif
void* NewMovieFromProperties(void);
void* NewMovieFromScrap(void);
void* NewMovieFromStorage(void);
void* NewMovieFromStorageOffset(void);
void* NewMovieFromUserProc(void);
void* NewMoviePrePrerollCompleteUPP(void);
void* NewMoviePreviewCallOutUPP(void);
void* NewMovieProgressUPP(void);
void* NewMovieRgnCoverUPP(void);
#if __LP64__
void* NewMovieTrack(void);
#endif
void* NewMoviesErrorUPP(void);
void* NewMusicMIDIReadHookUPP(void);
void* NewMusicMIDISendUPP(void);
void* NewMusicOfflineDataUPP(void);
void* NewPBOpenUPP(void);
void* NewPrePrerollCompleteUPP(void);
void* NewPreprocessInstructionHandlerUPP(void);
void* NewPutNeedRoomUPP(void);
void* NewPutPatchLongUPP(void);
void* NewQDPixUPP(void);
void* NewQTAllDataDoneCompleteUPP(void);
void* NewQTAllocatorAllocateUPP(void);
void* NewQTAllocatorDisposeAllocatorUPP(void);
void* NewQTAllocatorFreeUPP(void);
void* NewQTAllocatorReallocateUPP(void);
void* NewQTBandwidthNotificationUPP(void);
#if __LP64__
void* NewQTCallBackUPP(void);
#endif
void* NewQTComponentPropertyListenerFilterUPP(void);
void* NewQTComponentPropertyListenerUPP(void);
void* NewQTDRMPrivAPICallBackUPP(void);
void* NewQTDataDoneCompleteUPP(void);
void* NewQTDataStashValueDisposeUPP(void);
void* NewQTEffectListFilterUPP(void);
void* NewQTFlattenCallBackUPP(void);
void* NewQTGenerateHashValueUPP(void);
void* NewQTHashKeysAreEqualUPP(void);
void* NewQTMemPoolCallBackUPP(void);
void* NewQTMessageDispatchUPP(void);
void* NewQTMissingSoftwareCallbackUPP(void);
void* NewQTMoviePropertyListenerUPP(void);
void* NewQTMovieStatusPropertyListenerUPP(void);
void* NewQTNextTaskNeededSoonerCallbackUPP(void);
void* NewQTProcessPropertyListenerUPP(void);
void* NewQTReleaseKeyAndValueUPP(void);
void* NewQTRestrictions(void);
void* NewQTRetainKeyAndValueUPP(void);
void* NewQTSDataDispatchFilterUPP(void);
void* NewQTSDialogSettingsUPP(void);
void* NewQTSModalFilterUPP(void);
void* NewQTSNotificationUPP(void);
void* NewQTSPanelFilterUPP(void);
void* NewQTSSourcerDataReleaseUPP(void);
void* NewQTSStreamModuleUPP(void);
void* NewQTSTrackHinterProgressUPP(void);
void* NewQTSyncTaskUPP(void);
void* NewQTTrackPropertyListenerUPP(void);
void* NewQTUpdateMovieProfileCallbackUPP(void);
void* NewQTUpdateTrackProfileCallbackUPP(void);
void* NewQTVRBackBufferImagingUPP(void);
void* NewQTVREnteringNodeUPP(void);
void* NewQTVRImagingCompleteUPP(void);
void* NewQTVRInterceptUPP(void);
void* NewQTVRLeavingNodeUPP(void);
void* NewQTVRMouseOverHotSpotUPP(void);
void* NewQTWorkContextDataReleaseUPP(void);
void* NewRTPMPDataReleaseUPP(void);
void* NewRTPPBCallbackUPP(void);
void* NewSCModalFilterUPP(void);
void* NewSCModalHookUPP(void);
void* NewSFModalFilterUPP(void);
void* NewSGAddFrameBottleUPP(void);
void* NewSGCompressBottleUPP(void);
void* NewSGCompressCompleteBottleUPP(void);
void* NewSGDataUPP(void);
void* NewSGDisplayBottleUPP(void);
void* NewSGDisplayCompressBottleUPP(void);
void* NewSGGrabBottleUPP(void);
void* NewSGGrabCompleteBottleUPP(void);
void* NewSGGrabCompressCompleteBottleUPP(void);
void* NewSGModalFilterUPP(void);
void* NewSGTransferFrameBottleUPP(void);
void* NewSHChunkDataReleaseUPP(void);
void* NewSHNotificationUPP(void);
void* NewSHSendDataUPP(void);
void* NewSequenceFilterDataUPP(void);
void* NewSprite(void);
void* NewSpriteWorld(void);
void* NewStartDocumentHandlerUPP(void);
void* NewStartElementHandlerUPP(void);
void* NewStdPixUPP(void);
void* NewTextMediaUPP(void);
void* NewTimeBase(void);
void* NewTrackEditState(void);
#if __LP64__
void* NewTrackMedia(void);
#endif
void* NewTrackTransferUPP(void);
#if __LP64__
void* NewTuneCallBackUPP(void);
void* NewTunePlayCallBackUPP(void);
#endif
void* NewTweenerDataUPP(void);
void* NewTypedHandleClear(void);
void* NewUpdaterAppHandleMenuEventUPP(void);
void* NewUseThisTrackForTimeTableUPP(void);
void* NewUserData(void);
void* NewUserDataFromHandle(void);
void* NewVdigIntUPP(void);
void* NewYUVPtrsUPP(void);
void* OpenADataHandler(void);
void* OpenADataHandler2(void);
#if __LP64__
void* OpenMovieFile(void);
#endif
void* OpenMovieFileUnicode(void);
void* OpenMovieStorage(void);
void* OpenPreviewComponentForFile(void);
void* OptionDown(void);
void* PasteHandleIntoMovie(void);
void* PasteMovieSelection(void);
void* PatchAtomSize(void);
void* PlayMoviePreview(void);
void* PluginHelperCanDo(void);
void* PluginHelperClose(void);
void* PluginHelperCreateMIMETypesPreferences(void);
void* PluginHelperFindPotentialImporters(void);
void* PluginHelperFindPotentialImportersForMIMEType(void);
void* PluginHelperFindPotentialImportersForQTMediaType(void);
void* PluginHelperGetInfo(void);
void* PluginHelperGetQTMIMEMappingPrefs(void);
void* PluginHelperGetQTMIMEMappingStrings(void);
void* PluginHelperInstallFileTypesAssociation(void);
void* PluginHelperInstallPlugins(void);
void* PluginHelperOpen(void);
void* PluginHelperRegister(void);
void* PluginHelperRegisterAllWhackers(void);
void* PluginHelperSetInfo(void);
void* PluginHelperSetQTMIMEMappingPrefs(void);
void* PluginHelperTarget(void);
void* PluginHelperVersion(void);
void* PrePrerollMovie(void);
void* PreflightMovie(void);
#if __LP64__
void* PrerollMovie(void);
#endif
void* PreviewEvent(void);
void* PreviewMakePreview(void);
void* PreviewMakePreviewFromDataRef(void);
void* PreviewMakePreviewReference(void);
void* PreviewMakePreviewReferenceFromDataRef(void);
void* PreviewShowData(void);
void* PrivateAllocateTrackAudioSubContext(void);
void* PrivateCreateMovieAlias(void);
void* PrivateCreateMovieAlias_priv(void);
void* PrivateGetMaxLoadedTimeInMovie(void);
void* PrivateGetMovieLoadState(void);
void* PrivateGetUserDataItem(void);
void* PrivateQTGetMoviePlayabilityState(void);
void* PrivateReleaseTrackAudioSubContext(void);
void* PrivateSetMovieAudioContext(void);
void* PrivateUpdateMovieAudioSummaryInfo(void);
void* ProcessOneQuickTimeErrorDialogEvent(void);
void* ProgressCloseMessage(void);
void* ProgressGetICMProc(void);
void* ProgressGetMovieProc(void);
void* ProgressOpenMessage(void);
void* ProgressSetCenterDevice(void);
void* ProgressSetCenterPort(void);
void* ProgressSetPrompt(void);
void* ProgressUpdateMessage(void);
void* PtInDSequenceData(void);
void* PtInMovie(void);
void* PtInTrack(void);
void* PutAtomSizeID(void);
void* PutHandleOfSize(void);
void* PutHandlerAtom(void);
void* PutMovieForDataRefIntoHandle(void);
void* PutMovieForDataRefIntoHandleWithJournal(void);
void* PutMovieIntoDataFork(void);
void* PutMovieIntoDataFork64(void);
void* PutMovieIntoHandle(void);
void* PutMovieIntoStorage(void);
void* PutMovieIntoTypedHandle(void);
void* PutMovieOnScrap(void);
void* PutSizedHandle(void);
void* PutTrackReferenceAtom(void);
void* PutUserData(void);
void* PutUserDataAtom(void);
void* PutUserDataIntoHandle(void);
void* QDImageQueueVUActiveStateChanged(void);
void* QDImageQueueVUCopyAndEnqueue(void);
void* QDImageQueueVUEraseOffscreen(void);
void* QDImageQueueVUFlush(void);
void* QDImageQueueVUGetGWorld(void);
void* QDImageQueueVUInitializeOffscreen(void);
void* QDImageQueueVUReleasePreviousOffscreen(void);
void* QTAddComponentPropertyListener(void);
void* QTAddDeferredAction(void);
void* QTAddLeafToObjectSpecifier(void);
void* QTAddMovieError(void);
void* QTAddMovieErrorWithFlags(void);
void* QTAddMoviePropertyListener(void);
void* QTAddNewMovieRestrictions(void);
void* QTAddProcessPropertyListener(void);
void* QTAddStashedData(void);
void* QTAddTrackPropertyListener(void);
void* QTAllocateObjectToken(void);
void* QTAllocateObjectTokenForComponent(void);
void* QTAltGetComputerSpeed(void);
void* QTAreProAppsInstalledForQuickTimeProFeatures(void);
void* QTAudioAnalyzerCreate(void);
void* QTAudioAnalyzerCreateForTrack(void);
void* QTAudioAnalyzerDispose(void);
void* QTAudioAnalyzerGetBandFreqs(void);
void* QTAudioAnalyzerGetFreqLevels(void);
void* QTAudioAnalyzerGetNumBands(void);
void* QTAudioAnalyzerSetNumBands(void);
void* QTAudioChannelDescriptionsAreEquivalent(void);
void* QTAudioChannelLayoutContainsDuplicateDescriptions(void);
void* QTAudioChannelLayoutExpandIfPossible(void);
void* QTAudioChannelLayoutsAreEquivalent(void);
void* QTAudioContextAddProcessor(void);
void* QTAudioContextCreateForAudioDevice(void);
void* QTAudioContextCreateForCoreAudioDevice(void);
void* QTAudioContextCreateForSoundOutputComponent(void);
void* QTAudioContextCreateMovieSubContext(void);
void* QTAudioContextCreateSubContext(void);
void* QTAudioContextGetClientID(void);
void* QTAudioContextGetClientInfo(void);
void* QTAudioContextGetDebugString(void);
void* QTAudioContextGetParentContextFormat(void);
void* QTAudioContextInitialize(void);
void* QTAudioContextRegisterInsert(void);
void* QTAudioContextRelease(void);
void* QTAudioContextRemoveProcessor(void);
void* QTAudioContextReset(void);
void* QTAudioContextRetain(void);
void* QTAudioContextSendMessage(void);
void* QTAudioContextSetClientID(void);
void* QTAudioContextSetClientInfo(void);
void* QTAudioContextSetDebugString(void);
void* QTAudioContextSetProperty(void);
void* QTAudioContextStart(void);
void* QTAudioContextStartRootContext(void);
void* QTAudioContextStop(void);
void* QTAudioContextStopRootContext(void);
void* QTAudioContextTask(void);
void* QTAudioContextTaskRootContext(void);
void* QTAudioContextUninitialize(void);
void* QTAudioDeviceContextCreate(void);
void* QTAudioOutputProcContextCreate(void);
void* QTAudioPullTimeStampGeneratorAddOutputTime(void);
void* QTAudioPullTimeStampGeneratorAdvanceInputTime(void);
void* QTAudioPullTimeStampGeneratorCreate(void);
void* QTAudioPullTimeStampGeneratorDispose(void);
void* QTAudioPullTimeStampGeneratorGenerateInputTime(void);
void* QTAudioPullTimeStampGeneratorGetStartInputAtZero(void);
void* QTAudioPullTimeStampGeneratorReset(void);
void* QTAudioPullTimeStampGeneratorSetStartInputAtZero(void);
void* QTAudioPushTimeStampGeneratorAddInputTime(void);
void* QTAudioPushTimeStampGeneratorAdvanceOutputTime(void);
void* QTAudioPushTimeStampGeneratorCreate(void);
void* QTAudioPushTimeStampGeneratorDispose(void);
void* QTAudioPushTimeStampGeneratorGenerateOutputTime(void);
void* QTAudioPushTimeStampGeneratorGetStartOutputAtZero(void);
void* QTAudioPushTimeStampGeneratorReset(void);
void* QTAudioPushTimeStampGeneratorSetStartOutputAtZero(void);
void* QTBandwidthRelease(void);
void* QTBandwidthRequest(void);
void* QTBandwidthRequestForTimeBase(void);
void* QTBeginUserInteractionSuppression(void);
void* QTBuildListOfExportComponents(void);
void* QTBuyProNow(void);
void* QTCacheHFlush(void);
void* QTCacheHReadData(void);
void* QTCacheHWriteData(void);
void* QTCallocWithError(void);
void* QTCanMoviePlayThrough(void);
void* QTChannelLayoutAccumulatorAppend(void);
void* QTChannelLayoutAccumulatorCreate(void);
void* QTChannelLayoutAccumulatorDispose(void);
void* QTChannelLayoutAccumulatorGetLayout(void);
void* QTChannelLayoutAccumulatorGetLayoutSize(void);
void* QTChannelLayoutAccumulatorGetNumChannels(void);
void* QTChannelLayoutAccumulatorRemapMonoIfPossible(void);
void* QTChannelLayoutAccumulatorsAreEquivalent(void);
void* QTCheckMovieSecurity(void);
void* QTChunkPoolCallForEachFreePoolMember(void);
void* QTChunkPoolCallForEachPoolMember(void);
void* QTChunkPoolCountBlocksInUse(void);
void* QTChunkPoolCreate(void);
void* QTChunkPoolRelease(void);
void* QTChunkPoolRetain(void);
void* QTChunkPoolReturnBlock(void);
void* QTChunkPoolUseBlock(void);
void* QTClearMovieErrorList(void);
void* QTCloseDialog(void);
void* QTCodecClockGetRate(void);
void* QTCodecClockSetRate(void);
void* QTCodecClockSetTime(void);
void* QTCompareTrackMediaCompatibility(void);
void* QTComponentPropertyListenerCollectionAddDeferredListener(void);
void* QTComponentPropertyListenerCollectionAddListener(void);
void* QTComponentPropertyListenerCollectionCreate(void);
void* QTComponentPropertyListenerCollectionDispatchDeferredIfNeeded(void);
void* QTComponentPropertyListenerCollectionHasListenersForProperty(void);
void* QTComponentPropertyListenerCollectionIsEmpty(void);
void* QTComponentPropertyListenerCollectionMakeDeferrable(void);
void* QTComponentPropertyListenerCollectionNotifyListeners(void);
void* QTComponentPropertyListenerCollectionRemoveListener(void);
void* QTConvertBytesToCharacter(void);
void* QTConvertCharacterToBytes(void);
void* QTConvertLineFeeds(void);
void* QTConvertSoundDescription(void);
void* QTCopyAtom(void);
void* QTCopyAtomDataToHandle(void);
void* QTCopyAtomDataToPtr(void);
void* QTCopyMediaMetaData(void);
void* QTCopyMovieMetaData(void);
void* QTCopyMovieProfileInformation(void);
void* QTCopyObjectInterface(void);
void* QTCopyObjectInterfaceByClassAndID(void);
void* QTCopyObjectInterfaceByIndex(void);
void* QTCopyObjectInterfaceByName(void);
void* QTCopySampleMetaData(void);
void* QTCopyTrackMetaData(void);
void* QTCopyTrackProfileInformation(void);
void* QTCopyUnclonedMediaIntoClonedMedia(void);
void* QTCoreAudioErrToMacErr(void);
void* QTCountBytesForCharacters(void);
void* QTCountCharactersForBytes(void);
void* QTCountChildrenOfType(void);
void* QTCountChildrenOfTypeWithSizeCheck(void);
void* QTCountMovieErrorsOfType(void);
void* QTCountWarholResources(void);
void* QTCreateChannelLayoutForUnmarkedAudio(void);
void* QTCreateMessage(void);
void* QTCreateNullPixelBuffer(void);
void* QTCreateNumericKeyForOSTypePair(void);
void* QTCreateObjectInterfaceDictionaryFromXMLData(void);
void* QTCreateStandardParameterDialog(void);
void* QTCreateUUID(void);
void* QTDRMPrivAPICheckMovieSecurity(void);
void* QTDRMPrivAPICheckTrackSecurity(void);
void* QTDRMPrivAPIInitialize(void);
void* QTDataObjectCopy(void);
void* QTDataObjectCreateInstance(void);
void* QTDataObjectGetClassID(void);
void* QTDataObjectGetDataPtr(void);
void* QTDataObjectGetPropertiesBulk(void);
void* QTDataObjectGetProperty(void);
void* QTDataObjectGetSuperclassID(void);
void* QTDataObjectIsKindOfClass(void);
void* QTDataObjectIsMemberOfClass(void);
void* QTDataObjectRegisterClass(void);
void* QTDataObjectSendMessage(void);
void* QTDataObjectSendMessageToInstanceOfClass(void);
void* QTDataObjectSetPropertiesBulk(void);
void* QTDataObjectSetProperty(void);
void* QTDataObjectUnregisterClass(void);
void* QTDataSourceDispose(void);
void* QTDataSourceGetProperty(void);
void* QTDataSourceGetPropertyInfo(void);
void* QTDataSourceNew(void);
void* QTDataSourceNewWithFlags(void);
void* QTDataSourceSetProperty(void);
void* QTDataSourceTask(void);
void* QTDebugKeysGetBoolean(void);
void* QTDebugKeysGetInteger(void);
void* QTDebugKeysGetString(void);
void* QTDebugShowMeTheBackTrace(void);
void* QTDismissStandardParameterDialog(void);
void* QTDispatchComponentMessage(void);
void* QTDisplayTimeRangeToCopyBoundaryDecodeTimeRange(void);
void* QTDisposeAtomContainer(void);
void* QTDisposeHandle(void);
void* QTDisposeObjectToken(void);
void* QTDisposePtr(void);
void* QTDisposeTween(void);
void* QTDoCallBacks(void);
void* QTDoMetaDataCommandWithMessage(void);
void* QTDoTween(void);
void* QTDoTweenPtr(void);
void* QTDrawErrorIntoGWorld(void);
void* QTDrawGrayDialogBox(void);
void* QTDuplicateObjectSpecifier(void);
void* QTEmptyHandle(void);
void* QTEnableMovieFileTypeInfo(void);
void* QTEndUserInteractionSuppression(void);
void* QTEndianAudioChannelLayout_BtoN(void);
void* QTEndianAudioChannelLayout_NtoB(void);
void* QTEndianAudioStreamBasicDescription_BtoN(void);
void* QTEndianAudioStreamBasicDescription_NtoB(void);
void* QTEqualUUIDs(void);
void* QTEquivalentLanguageCodes(void);
void* QTExportSessionConvertToHandle(void);
void* QTExportSessionCreate(void);
void* QTExportSessionCreateFromHandle(void);
void* QTExportSessionGetTargetDataRef(void);
void* QTExportSessionPerform(void);
void* QTExportSessionRelease(void);
void* QTExportSessionShowUI(void);
void* QTFileExtensionToFileType(void);
void* QTFillOutBasicDescriptionFieldsCompletely(void);
void* QTFindChildByID(void);
void* QTFindChildByIndex(void);
void* QTFindFolder(void);
void* QTFrameGrayRect(void);
void* QTGetAccessKeys(void);
void* QTGetAtomDataPtr(void);
void* QTGetAtomDataPtrWithSizeCheck(void);
void* QTGetAtomParent(void);
void* QTGetAtomTypeAndID(void);
void* QTGetAudioChannelCountFromLayout(void);
void* QTGetAudioPacketInfo(void);
void* QTGetBuyProURL(void);
void* QTGetComponentProperty(void);
void* QTGetComponentPropertyInfo(void);
void* QTGetConnectionSpeedFromPrefs(void);
void* QTGetCurrentMessageTarget(void);
void* QTGetDataHandlerDirectoryDataReference(void);
void* QTGetDataHandlerFullPath(void);
void* QTGetDataHandlerFullPathCFString(void);
void* QTGetDataHandlerFullPathUnicode(void);
void* QTGetDataHandlerTargetName(void);
void* QTGetDataHandlerTargetNameCFString(void);
void* QTGetDataHandlerTargetNameUnicode(void);
void* QTGetDataRefMaxFileOffset(void);
void* QTGetDataReferenceDirectoryDataReference(void);
void* QTGetDataReferenceFullPath(void);
void* QTGetDataReferenceFullPathCFString(void);
void* QTGetDataReferenceFullPathUnicode(void);
void* QTGetDataReferenceTargetName(void);
void* QTGetDataReferenceTargetNameCFString(void);
void* QTGetDataReferenceTargetNameUnicode(void);
void* QTGetEffectSpeed(void);
void* QTGetEffectsList(void);
void* QTGetEffectsListExtended(void);
void* QTGetFileNameExtension(void);
void* QTGetHandleSize(void);
void* QTGetLanguageCodeInfo(void);
void* QTGetLanguageCodeInfoFromLocale(void);
void* QTGetLeafFromObjectSpecifier(void);
void* QTGetMIMETypeInfo(void);
void* QTGetMediaChunkCount(void);
void* QTGetMediaChunkDataHandler(void);
void* QTGetMediaChunkInfo(void);
void* QTGetMediaSampleSizes(void);
void* QTGetMessageAttribute(void);
void* QTGetMessageBubbles(void);
void* QTGetMessageDefaultActionCanceled(void);
void* QTGetMessageIsCancelable(void);
void* QTGetMessagePhase(void);
void* QTGetMessagePropagationCanceled(void);
void* QTGetMessageTarget(void);
void* QTGetMetaDataPropertyWithMessage(void);
void* QTGetMissingSoftwareNotificationInfo(void);
void* QTGetMovieErrorList(void);
void* QTGetMovieFileTypePublicHandle(void);
void* QTGetMovieMissingComponents(void);
void* QTGetMovieObjectToken(void);
void* QTGetMoviePlayabilityState(void);
void* QTGetMoviePrivateInfo(void);
void* QTGetMovieProperty(void);
void* QTGetMoviePropertyInfo(void);
void* QTGetMovieRestrictions(void);
void* QTGetMovieSecurityPolicy(void);
void* QTGetNewDialog(void);
void* QTGetNextChildType(void);
void* QTGetOSTypePairFromNumericKey(void);
void* QTGetObjectChild(void);
void* QTGetObjectChildCount(void);
void* QTGetObjectParent(void);
void* QTGetObjectProperty(void);
void* QTGetObjectSibling(void);
void* QTGetObjectToken(void);
void* QTGetObjectTokenForComponent(void);
void* QTGetPerThreadStorage(void);
void* QTGetPixMapHandleGammaLevel(void);
void* QTGetPixMapHandleRequestedGammaLevel(void);
void* QTGetPixMapHandleRowBytes(void);
void* QTGetPixMapPtrGammaLevel(void);
void* QTGetPixMapPtrRequestedGammaLevel(void);
void* QTGetPixMapPtrRowBytes(void);
void* QTGetPixelFormatDepthForImageDescription(void);
void* QTGetPixelSize(void);
void* QTGetProcessProperty(void);
void* QTGetProcessPropertyInfo(void);
void* QTGetPtrSize(void);
void* QTGetSampleMetaDataAssociation(void);
void* QTGetSampleMetaDataKeyAtIndex(void);
void* QTGetStashedData(void);
void* QTGetSupportedRestrictions(void);
void* QTGetTextEncodingFromISOLangCode(void);
void* QTGetTextEncodingFromLangCode(void);
void* QTGetThreadGuardMode(void);
void* QTGetTimeUntilNextTask(void);
void* QTGetToolboxPerThreadStorage(void);
void* QTGetTrackProperty(void);
void* QTGetTrackPropertyInfo(void);
void* QTGetWallClockTimeBase(void);
void* QTGetWarholIndResource(void);
void* QTGetWarholIndString(void);
void* QTGetWarholResource(void);
void* QTHGetState(void);
void* QTHLock(void);
void* QTHSetState(void);
void* QTHUnlock(void);
void* QTHandAndHand(void);
void* QTHandToHand(void);
void* QTHashTableAddKeyAndValuePair(void);
void* QTHashTableCapacity(void);
void* QTHashTableCreate(void);
void* QTHashTableGetValueForKey(void);
void* QTHashTableIteratorCreate(void);
void* QTHashTableIteratorCurrent(void);
void* QTHashTableIteratorDispose(void);
void* QTHashTableIteratorFirst(void);
void* QTHashTableIteratorNext(void);
void* QTHashTableIteratorReset(void);
void* QTHashTableOccupiedCount(void);
void* QTHashTableRelease(void);
void* QTHashTableRemoveAllKeys(void);
void* QTHashTableRemoveKeyValuePair(void);
void* QTHashTableRetain(void);
void* QTHideSheetWindow(void);
void* QTIdentifyTextBufferFormat(void);
void* QTIdleManagerClose(void);
void* QTIdleManagerGetNextIdleTime(void);
void* QTIdleManagerNeedsAnIdle(void);
void* QTIdleManagerOpen(void);
void* QTIdleManagerSetNextIdleTime(void);
void* QTIdleManagerSetNextIdleTimeDelta(void);
void* QTIdleManagerSetNextIdleTimeNever(void);
void* QTIdleManagerSetNextIdleTimeNow(void);
void* QTIdleManagerSetParent(void);
void* QTImageQueueConnect(void);
void* QTImageQueueCreate(void);
void* QTImageQueueDispose(void);
void* QTImageQueueEnqueue(void);
void* QTImageQueueFlush(void);
void* QTImageQueueGetTrackingCallback(void);
void* QTImageQueueSetTrackingCallback(void);
void* QTInsertChild(void);
void* QTInsertChildren(void);
void* QTInstallDialogEventHandlers(void);
void* QTInstallFrequentTimer(void);
void* QTInstallMessageHandler(void);
void* QTInstallMessageHandlerForComponent(void);
void* QTInstallNextTaskNeededSoonerCallback(void);
void* QTInternalGetAudioInfo(void);
void* QTIsMovieFileTypeInfoEnabled(void);
void* QTIsNullPixelBuffer(void);
void* QTIsSheet(void);
void* QTIsStandardParameterDialogEvent(void);
void* QTIsUserInteractionAllowed(void);
void* QTIsUserInteractionAllowed2(void);
void* QTListAttributeRefClone(void);
void* QTListAttributeRefDispose(void);
void* QTListAttributeRefNew(void);
void* QTListCopyAttributeDataToPtr(void);
void* QTListCopyElementDataToPtr(void);
void* QTListCopySublist(void);
void* QTListCountAttributes(void);
void* QTListCountChildElements(void);
void* QTListCutSublist(void);
void* QTListDeleteAttribute(void);
void* QTListDeleteElement(void);
void* QTListDeleteSublist(void);
void* QTListDispose(void);
void* QTListElementRefClone(void);
void* QTListElementRefDispose(void);
void* QTListElementRefGetList(void);
void* QTListElementRefNew(void);
void* QTListFindAttributeByIndex(void);
void* QTListFindAttributeByName(void);
void* QTListFindAttributeParentElement(void);
void* QTListFindChildElementByPathName(void);
void* QTListFindElementByIndex(void);
void* QTListFindElementByName(void);
void* QTListFindParentElement(void);
void* QTListFindRootElement(void);
void* QTListGetAttributeIndex(void);
void* QTListGetAttributeName(void);
void* QTListGetAttributeTypeAndSize(void);
void* QTListGetElementIndex(void);
void* QTListGetElementName(void);
void* QTListGetElementPathName(void);
void* QTListGetElementTypeAndSize(void);
void* QTListInsertNewAttribute(void);
void* QTListInsertNewElement(void);
void* QTListNew(void);
void* QTListPasteSublist(void);
void* QTListReadFromXML(void);
void* QTListSetAttributeDataAs(void);
void* QTListSetAttributeName(void);
void* QTListSetElementDataAs(void);
void* QTListSetElementName(void);
void* QTListSetMatchingElementData(void);
void* QTListValidateDataType(void);
void* QTListWriteToXML(void);
void* QTLockContainer(void);
void* QTMIDIGetMIDIPorts(void);
void* QTMIDISendMIDI(void);
void* QTMIDIUseReceivePort(void);
void* QTMIDIUseSendPort(void);
void* QTMLCreateMutex(void);
void* QTMLDestroyMutex(void);
void* QTMLGrabMutex(void);
void* QTMLReturnMutex(void);
void* QTMLTryGrabMutex(void);
void* QTMLYieldCPU(void);
void* QTMLYieldCPUTime(void);
void* QTMallocWithError(void);
void* QTMapToISOLanguageCode(void);
void* QTMediaKeyDisposeList(void);
void* QTMediaKeyGetBooleanValue(void);
void* QTMediaKeyIsSet(void);
void* QTMetaDataAddItem(void);
void* QTMetaDataCopyItemValueAsCFType(void);
void* QTMetaDataCreateDataAsCFType(void);
void* QTMetaDataCreateFromBuffer(void);
void* QTMetaDataGetBytes(void);
void* QTMetaDataGetContainerProperty(void);
void* QTMetaDataGetContainerPropertyInfo(void);
void* QTMetaDataGetItemCountWithKey(void);
void* QTMetaDataGetItemProperty(void);
void* QTMetaDataGetItemPropertyInfo(void);
void* QTMetaDataGetItemValue(void);
void* QTMetaDataGetItemWithPersistentID(void);
void* QTMetaDataGetNextItem(void);
void* QTMetaDataGetProperty(void);
void* QTMetaDataGetPropertyInfo(void);
void* QTMetaDataNew(void);
void* QTMetaDataNewFromBuffer(void);
void* QTMetaDataNewFromBufferWithOwner(void);
void* QTMetaDataNewFromQTMetaData(void);
void* QTMetaDataRelease(void);
void* QTMetaDataRemoveItem(void);
void* QTMetaDataRemoveItemsWithKey(void);
void* QTMetaDataRetain(void);
void* QTMetaDataSetContainerProperty(void);
void* QTMetaDataSetItem(void);
void* QTMetaDataSetItemProperty(void);
void* QTMetaDataSetProperty(void);
void* QTMovieExportSessionCopySerializedState(void);
void* QTMovieExportSessionDoUserDialog(void);
void* QTMovieExportSessionInitializeFromSerializedState(void);
void* QTMovieExportSessionPerform(void);
void* QTMovieExportSessionTask(void);
void* QTMovieNeedsTimeTable(void);
void* QTMovieNeedsTimeToExtentTable(void);
void* QTMovieStatusAddPropertyListener(void);
void* QTMovieStatusGetDataContainerProperty(void);
void* QTMovieStatusGetDataContainerPropertyInfo(void);
void* QTMovieStatusGetProperty(void);
void* QTMovieStatusGetPropertyInfo(void);
void* QTMovieStatusRemovePropertyListener(void);
void* QTMovieStatusSetDataContainerProperty(void);
void* QTMovieStatusSetProperty(void);
void* QTMovieStatusTask(void);
void* QTMunger(void);
void* QTNewAlias(void);
void* QTNewAtomContainer(void);
void* QTNewDataReferenceFromCFURL(void);
void* QTNewDataReferenceFromFSRef(void);
void* QTNewDataReferenceFromFSRefCFString(void);
void* QTNewDataReferenceFromFSRefUnicode(void);
void* QTNewDataReferenceFromFSSpec(void);
void* QTNewDataReferenceFromFullPath(void);
void* QTNewDataReferenceFromFullPathCFString(void);
void* QTNewDataReferenceFromFullPathUnicode(void);
void* QTNewDataReferenceFromRelativePath(void);
void* QTNewDataReferenceFromRelativePathCFString(void);
void* QTNewDataReferenceFromRelativePathUnicode(void);
void* QTNewDataReferenceFromURL(void);
void* QTNewDataReferenceFromURLCFString(void);
void* QTNewDataReferenceFromURLUnicode(void);
void* QTNewDataReferenceWithDirectory(void);
void* QTNewDataReferenceWithDirectoryCFString(void);
void* QTNewDataReferenceWithDirectoryUnicode(void);
void* QTNewEmptyHandle(void);
void* QTNewGWorld(void);
void* QTNewHandle(void);
void* QTNewHandleClear(void);
void* QTNewObjectSpecifier(void);
void* QTNewPtr(void);
void* QTNewPtrClear(void);
void* QTNewRegionForStorage(void);
void* QTNewRegionFromStorage(void);
void* QTNewTween(void);
void* QTNewTypedHandle(void);
void* QTNewTypedHandleClear(void);
void* QTNextChildAnyType(void);
void* QTNotifyMovieHasClosed(void);
void* QTOpenControlPanel(void);
void* QTOpenGLTextureContextCreate(void);
void* QTOpenSelection(void);
void* QTOpenURLInPlayer(void);
void* QTOpenUpdater(void);
void* QTParseReferenceAtom(void);
void* QTParseTextHREF(void);
void* QTPhotoDefineHuffmanTable(void);
void* QTPhotoDefineQuantizationTable(void);
void* QTPhotoSetRestartInterval(void);
void* QTPhotoSetSampling(void);
void* QTPixelBufferContextCreate(void);
void* QTPostNotification(void);
void* QTPostNotificationMessage(void);
void* QTPreventDefaultMessageAction(void);
void* QTPrintAudioBufferList(void);
void* QTPrintAudioChannelLayout(void);
void* QTPrintAudioTimeStamp(void);
void* QTPrintBasicDescription(void);
void* QTPrintHALDeviceDataSources(void);
void* QTPrintMagicCookie(void);
void* QTPrintStreamBasicDescriptionWithFormat(void);
void* QTPtrAndHand(void);
void* QTPtrToHand(void);
void* QTPtrToXHand(void);
void* QTReEncodeTextBuff(void);
void* QTReEncodeTextHandle(void);
void* QTReEncodeTextHandleFromNative(void);
void* QTReEncodeTextHandleToNative(void);
void* QTReEncodeTextHandleToNativeUsingCF(void);
void* QTReallocateHandle(void);
void* QTRecoverHandle(void);
void* QTRegisterAccessKey(void);
void* QTRegisterCooperativeThread(void);
void* QTRegisterThreadWithGarbageCollector(void);
void* QTReleaseLicensedTechnology(void);
void* QTReleaseObjectSpecifier(void);
void* QTReleaseToolboxPerThreadStorage(void);
void* QTRemoveAtom(void);
void* QTRemoveChildren(void);
void* QTRemoveComponentPropertyListener(void);
void* QTRemoveFrequentTimer(void);
void* QTRemoveMessageHandler(void);
void* QTRemoveMoviePropertyListener(void);
void* QTRemoveProcessPropertyListener(void);
void* QTRemoveStashedData(void);
void* QTRemoveTrackPropertyListener(void);
void* QTReplaceAtom(void);
void* QTReportMissingSoftware(void);
void* QTRequestLicensedTechnology(void);
void* QTResolveObjectSpecifier(void);
void* QTRestrictionsGetIndClass(void);
void* QTRestrictionsGetInfo(void);
void* QTRestrictionsGetItem(void);
void* QTRestrictionsSetItem(void);
void* QTRetainObjectSpecifier(void);
void* QTSAllocBuffer(void);
void* QTSAllocMemPtr(void);
void* QTSAutoConfigCancel(void);
void* QTSAutoConfigConnection(void);
void* QTSAutoConfigIdle(void);
void* QTSBandwidthCacheDispose(void);
void* QTSBandwidthCacheInitialize(void);
void* QTSBandwidthCacheLookup(void);
void* QTSBandwidthCacheSave(void);
void* QTSBandwidthCacheUpdate(void);
void* QTSBase64Decode(void);
void* QTSBase64DecodeToBuffer(void);
void* QTSBase64Encode(void);
void* QTSBase64EncodeToBuffer(void);
void* QTSCondAboutToClose(void);
void* QTSCondAddLeafSettings(void);
void* QTSCondAddNextConductor(void);
void* QTSCondAddSourcer(void);
void* QTSCondDisposeStream(void);
void* QTSCondGetActiveSegment(void);
void* QTSCondGetClip(void);
void* QTSCondGetDimensions(void);
void* QTSCondGetEnable(void);
void* QTSCondGetFlags(void);
void* QTSCondGetGWorld(void);
void* QTSCondGetGraphicsMode(void);
void* QTSCondGetIndSourcer(void);
void* QTSCondGetIndStream(void);
void* QTSCondGetInfo(void);
void* QTSCondGetMatrix(void);
void* QTSCondGetNextIndConductor(void);
void* QTSCondGetNotificationProc(void);
void* QTSCondGetNumSourcers(void);
void* QTSCondGetNumStreams(void);
void* QTSCondGetPicture(void);
void* QTSCondGetPlayHints(void);
void* QTSCondGetPreferredRate(void);
void* QTSCondGetPresenting(void);
void* QTSCondGetProperty(void);
void* QTSCondGetPropertyInfo(void);
void* QTSCondGetSettings(void);
void* QTSCondGetSettingsAsText(void);
void* QTSCondGetStreamMediaComponent(void);
void* QTSCondGetTimeBase(void);
void* QTSCondGetTimeScale(void);
void* QTSCondGetVisualContext(void);
void* QTSCondGetVolumes(void);
void* QTSCondHasCharacteristic(void);
void* QTSCondIdle(void);
void* QTSCondInitialize(void);
void* QTSCondInvalidateRegion(void);
void* QTSCondNewStream(void);
void* QTSCondPreroll(void);
void* QTSCondPreview(void);
void* QTSCondProcessNotification(void);
void* QTSCondRemoveNextConductor(void);
void* QTSCondRemoveSourcer(void);
void* QTSCondReset(void);
void* QTSCondSetActiveSegment(void);
void* QTSCondSetClip(void);
void* QTSCondSetDimensions(void);
void* QTSCondSetEnable(void);
void* QTSCondSetFlags(void);
void* QTSCondSetGWorld(void);
void* QTSCondSetGraphicsMode(void);
void* QTSCondSetInfo(void);
void* QTSCondSetLeafSettings(void);
void* QTSCondSetMatrix(void);
void* QTSCondSetNotificationProc(void);
void* QTSCondSetPlayHints(void);
void* QTSCondSetPreferredRate(void);
void* QTSCondSetPresenting(void);
void* QTSCondSetProperty(void);
void* QTSCondSetRate(void);
void* QTSCondSetSettings(void);
void* QTSCondSetTimeBase(void);
void* QTSCondSetTimeScale(void);
void* QTSCondSetVisualContext(void);
void* QTSCondSetVolumes(void);
void* QTSCondSettingsDialog(void);
void* QTSCondSettingsDialogGetPanelList(void);
void* QTSCondStart(void);
void* QTSCondStop(void);
void* QTSConvertBufferToUTF8(void);
void* QTSConvertUTF8ToBuffer(void);
void* QTSCopyMessage(void);
void* QTSDisposePresentation(void);
void* QTSDisposeStatHelper(void);
void* QTSDisposeStream(void);
void* QTSDupMessage(void);
void* QTSDuplicateMessage(void);
void* QTSExporterExport(void);
void* QTSExporterGetInfo(void);
void* QTSExporterSetInfo(void);
void* QTSFindMediaPacketizer(void);
void* QTSFindMediaPacketizerForPayloadID(void);
void* QTSFindMediaPacketizerForPayloadName(void);
void* QTSFindMediaPacketizerForTrack(void);
void* QTSFindNetworkComponent(void);
void* QTSFindReassemblerForPayloadID(void);
void* QTSFindReassemblerForPayloadName(void);
void* QTSFlattenMessage(void);
void* QTSFreeMessage(void);
void* QTSGetBase64MaxDecodeLength(void);
void* QTSGetBase64MaxEncodeLength(void);
void* QTSGetConductorPresentation(void);
void* QTSGetErrorString(void);
void* QTSGetLocalUniqueID(void);
void* QTSGetNetworkAppName(void);
void* QTSGetOrMakeStatAtomForStream(void);
void* QTSGetQTSUserAgentExtraTags(void);
void* QTSGetQTSVersionString(void);
void* QTSGetStreamMediaComponent(void);
void* QTSGetStreamPresentation(void);
void* QTSGetTaggedHandle(void);
void* QTSImporterGetInfo(void);
void* QTSImporterNewAtomContainerFromData(void);
void* QTSImporterNewAtomContainerFromDataRef(void);
void* QTSImporterNewAtomContainerFromFile(void);
void* QTSImporterSetInfo(void);
void* QTSInitializeMediaParams(void);
void* QTSInsertStatistic(void);
void* QTSInsertStatisticName(void);
void* QTSInsertStatisticUnits(void);
void* QTSLanguageTagStringToRegionTag(void);
void* QTSLogCopyGlobalLog(void);
void* QTSLogDisposeLog(void);
void* QTSLogFlush(void);
void* QTSLogGetContentFlags(void);
void* QTSLogGetContentType(void);
void* QTSLogGetRefCount(void);
void* QTSLogNewLog(void);
void* QTSLogNewLogForInstance(void);
void* QTSLogNewLogFromSpec(void);
void* QTSLogPrintf(void);
void* QTSLogRelease(void);
void* QTSLogRetain(void);
void* QTSLogSetContentFlags(void);
void* QTSLogSetContentType(void);
void* QTSLogSetMaxBufferSize(void);
void* QTSLogWriteChars(void);
void* QTSLogWriteEOL(void);
void* QTSLogWriteHexData(void);
void* QTSLogWriteNum(void);
void* QTSLogWritePString(void);
void* QTSLogWriteString(void);
void* QTSLogWriteTime(void);
void* QTSLogWriteToDiskIfBufferFull(void);
void* QTSMediaGetIndStreamInfo(void);
void* QTSMediaGetInfo(void);
void* QTSMediaSetIndStreamInfo(void);
void* QTSMediaSetInfo(void);
void* QTSMemAllocGetInfo(void);
void* QTSMemAllocSetHints(void);
void* QTSMemAllocSetInfo(void);
void* QTSMessageLength(void);
void* QTSModCreateStream(void);
void* QTSModDestroyStream(void);
void* QTSModGetComponent(void);
void* QTSModGetLinkEndRefCon(void);
void* QTSModGetNextLinkEnd(void);
void* QTSModGetNumLinkEnds(void);
void* QTSModGetOtherLinkEnd(void);
void* QTSModIdleStream(void);
void* QTSModInsertModule(void);
void* QTSModRemoveModule(void);
void* QTSModSendControl(void);
void* QTSModSendControlToLinkEndType(void);
void* QTSModSendData(void);
void* QTSModSendDataToLinkEndType(void);
void* QTSModSetLinkEndRefCon(void);
void* QTSNetworkGetInfo(void);
void* QTSNetworkGetNotificationProc(void);
void* QTSNetworkIdle(void);
void* QTSNetworkInitialize(void);
void* QTSNetworkLookupAddress(void);
void* QTSNetworkLookupLocal(void);
void* QTSNetworkReconnectLocal(void);
void* QTSNetworkReconnectRemote(void);
void* QTSNetworkSendData(void);
void* QTSNetworkSetInfo(void);
void* QTSNetworkSetNotificationProc(void);
void* QTSNetworkTerminate(void);
void* QTSNetworkThreadAddCallback(void);
void* QTSNetworkThreadCancelCallback(void);
void* QTSNetworkThreadCreate(void);
void* QTSNetworkThreadGetProperty(void);
void* QTSNetworkThreadRelease(void);
void* QTSNetworkThreadRetain(void);
void* QTSNetworkThreadSetProperty(void);
void* QTSNewHandle(void);
void* QTSNewPresentation(void);
void* QTSNewPresentationFromAtomContainer(void);
void* QTSNewPresentationFromData(void);
void* QTSNewPresentationFromDataRef(void);
void* QTSNewPresentationFromFile(void);
void* QTSNewPtr(void);
void* QTSNewSourcer(void);
void* QTSNewStatHelper(void);
void* QTSNewStreamBuffer(void);
void* QTSPrefsAddConnectionSetting(void);
void* QTSPrefsAddProxySetting(void);
void* QTSPrefsAddProxyUserInfo(void);
void* QTSPrefsFindConnectionByType(void);
void* QTSPrefsFindProxyByType(void);
void* QTSPrefsFindProxyUserInfoByType(void);
void* QTSPrefsGetActiveConnection(void);
void* QTSPrefsGetInstantOnSettings(void);
void* QTSPrefsGetNoProxyURLs(void);
void* QTSPrefsReset(void);
void* QTSPrefsSetActiveConnection(void);
void* QTSPrefsSetInstantOnSettings(void);
void* QTSPrefsSetNoProxyURLs(void);
void* QTSPresAddSourcer(void);
void* QTSPresExport(void);
void* QTSPresGetActiveSegment(void);
void* QTSPresGetClip(void);
void* QTSPresGetConductor(void);
void* QTSPresGetDimensions(void);
void* QTSPresGetEnable(void);
void* QTSPresGetFlags(void);
void* QTSPresGetGWorld(void);
void* QTSPresGetGraphicsMode(void);
void* QTSPresGetIndSourcer(void);
void* QTSPresGetIndStream(void);
void* QTSPresGetInfo(void);
void* QTSPresGetMatrix(void);
void* QTSPresGetNotificationProc(void);
void* QTSPresGetNumSourcers(void);
void* QTSPresGetNumStreams(void);
void* QTSPresGetPicture(void);
void* QTSPresGetPlayHints(void);
void* QTSPresGetPreferredRate(void);
void* QTSPresGetPresenting(void);
void* QTSPresGetProperty(void);
void* QTSPresGetPropertyInfo(void);
void* QTSPresGetSettings(void);
void* QTSPresGetSettingsAsText(void);
void* QTSPresGetStatusHandler(void);
void* QTSPresGetTimeBase(void);
void* QTSPresGetTimeScale(void);
void* QTSPresGetVisualContext(void);
void* QTSPresGetVolumes(void);
void* QTSPresHasCharacteristic(void);
void* QTSPresIdle(void);
void* QTSPresInvalidateRegion(void);
void* QTSPresNewStream(void);
void* QTSPresPreroll(void);
void* QTSPresPreroll64(void);
void* QTSPresPreview(void);
void* QTSPresPreview64(void);
void* QTSPresRemoveSourcer(void);
void* QTSPresSetActiveSegment(void);
void* QTSPresSetClip(void);
void* QTSPresSetDimensions(void);
void* QTSPresSetEnable(void);
void* QTSPresSetFlags(void);
void* QTSPresSetGWorld(void);
void* QTSPresSetGraphicsMode(void);
void* QTSPresSetInfo(void);
void* QTSPresSetMatrix(void);
void* QTSPresSetNotificationProc(void);
void* QTSPresSetPlayHints(void);
void* QTSPresSetPreferredRate(void);
void* QTSPresSetPresenting(void);
void* QTSPresSetProperty(void);
void* QTSPresSetSettings(void);
void* QTSPresSetStatusFlags(void);
void* QTSPresSetVisualContext(void);
void* QTSPresSetVolumes(void);
void* QTSPresSettingsDialog(void);
void* QTSPresSettingsDialogWithFilters(void);
void* QTSPresSkipTo(void);
void* QTSPresSkipTo64(void);
void* QTSPresStart(void);
void* QTSPresStop(void);
void* QTSRegionTagToLanguageTagString(void);
void* QTSReleaseMemPtr(void);
void* QTSSMAddLinkEnd(void);
void* QTSSMGetInfo(void);
void* QTSSMGetStreamModuleProc(void);
void* QTSSMHasCharacteristic(void);
void* QTSSMIdle(void);
void* QTSSMRcvControl(void);
void* QTSSMRcvData(void);
void* QTSSMRemoveLinkEnd(void);
void* QTSSMSendDataContents(void);
void* QTSSMSetInfo(void);
void* QTSSMSetStreamModuleProc(void);
void* QTSSURLNeedsNoProxy(void);
void* QTSSetNetworkAppName(void);
void* QTSSetTaggedHandle(void);
void* QTSSourcerAddLeafSettings(void);
void* QTSSourcerFlush(void);
void* QTSSourcerGetClip(void);
void* QTSSourcerGetDimensions(void);
void* QTSSourcerGetEnable(void);
void* QTSSourcerGetGWorld(void);
void* QTSSourcerGetIndSourcer(void);
void* QTSSourcerGetInfo(void);
void* QTSSourcerGetMatrix(void);
void* QTSSourcerGetMediaType(void);
void* QTSSourcerGetNumSourcers(void);
void* QTSSourcerGetPicture(void);
void* QTSSourcerGetSampleDescription(void);
void* QTSSourcerGetSettings(void);
void* QTSSourcerGetSettingsAsText(void);
void* QTSSourcerGetSourcerEnable(void);
void* QTSSourcerGetSrcRgn(void);
void* QTSSourcerGetTimeBase(void);
void* QTSSourcerGetTimeScale(void);
void* QTSSourcerGetVolumes(void);
void* QTSSourcerHasCharacteristic(void);
void* QTSSourcerIdle(void);
void* QTSSourcerInitialize(void);
void* QTSSourcerInvalidateRegion(void);
void* QTSSourcerMakeSourcerData(void);
void* QTSSourcerPreroll(void);
void* QTSSourcerPreview(void);
void* QTSSourcerSendDataIn(void);
void* QTSSourcerSendDataOut(void);
void* QTSSourcerSendGetInfo(void);
void* QTSSourcerSendMessage(void);
void* QTSSourcerSendSampleDescChangedIn(void);
void* QTSSourcerSendSampleDescChangedOut(void);
void* QTSSourcerSendSetInfo(void);
void* QTSSourcerSetClip(void);
void* QTSSourcerSetDimensions(void);
void* QTSSourcerSetEnable(void);
void* QTSSourcerSetGWorld(void);
void* QTSSourcerSetHints(void);
void* QTSSourcerSetInfo(void);
void* QTSSourcerSetLeafSettings(void);
void* QTSSourcerSetMatrix(void);
void* QTSSourcerSetMediaType(void);
void* QTSSourcerSetOutputSourcer(void);
void* QTSSourcerSetSampleDescription(void);
void* QTSSourcerSetSettings(void);
void* QTSSourcerSetSourcerEnable(void);
void* QTSSourcerSetTimeBase(void);
void* QTSSourcerSetTimeScale(void);
void* QTSSourcerSetVolumes(void);
void* QTSSourcerSettingsDialog(void);
void* QTSSourcerStart(void);
void* QTSSourcerStop(void);
void* QTSStatHelperGetNumStats(void);
void* QTSStatHelperGetStats(void);
void* QTSStatHelperNext(void);
void* QTSStatHelperResetIter(void);
void* QTSStatusHDisposeHandler(void);
void* QTSStatusHGetClip(void);
void* QTSStatusHGetDimensions(void);
void* QTSStatusHGetFlags(void);
void* QTSStatusHGetGWorld(void);
void* QTSStatusHGetGraphicsMode(void);
void* QTSStatusHGetIndPresentation(void);
void* QTSStatusHGetInfo(void);
void* QTSStatusHGetMatrix(void);
void* QTSStatusHGetNumPresentations(void);
void* QTSStatusHGetPicture(void);
void* QTSStatusHGetVolumes(void);
void* QTSStatusHIdle(void);
void* QTSStatusHInvalidateRegion(void);
void* QTSStatusHNewHandler(void);
void* QTSStatusHRemoveAllPresentations(void);
void* QTSStatusHRemovePresentation(void);
void* QTSStatusHSetClip(void);
void* QTSStatusHSetCurrentError(void);
void* QTSStatusHSetCurrentStatus(void);
void* QTSStatusHSetDimensions(void);
void* QTSStatusHSetFlags(void);
void* QTSStatusHSetGWorld(void);
void* QTSStatusHSetGraphicsMode(void);
void* QTSStatusHSetInfo(void);
void* QTSStatusHSetMatrix(void);
void* QTSStatusHSetPresentation(void);
void* QTSStatusHSetSendDataProc(void);
void* QTSStatusHSetVisualContext(void);
void* QTSStatusHSetVolumes(void);
void* QTSStreamBufferDataInfo(void);
void* QTSTimerCreate(void);
void* QTSTimerGetProperty(void);
void* QTSTimerGetPropertyInfo(void);
void* QTSTimerRelease(void);
void* QTSTimerRetain(void);
void* QTSTimerSetNextFireTimeFromNow(void);
void* QTSTimerSetProperty(void);
void* QTSTimerStart(void);
void* QTSTimerStop(void);
void* QTSTrackHinterAddLeafSettings(void);
void* QTSTrackHinterDoUserDialog(void);
void* QTSTrackHinterGetInfo(void);
void* QTSTrackHinterGetSettingsAsText(void);
void* QTSTrackHinterGetSettingsIntoAtomContainerAtAtom(void);
void* QTSTrackHinterHasCharacteristic(void);
void* QTSTrackHinterHintTrack(void);
void* QTSTrackHinterSetInfo(void);
void* QTSTrackHinterSetLeafSettings(void);
void* QTSTrackHinterSetSettingsFromAtomContainerAtAtom(void);
void* QTSTrackHinterValidate(void);
void* QTSVersionToString(void);
void* QTSampleNumToChunkNum(void);
void* QTSampleTableAddDataRef(void);
void* QTSampleTableAddEntriesFromSampleRefs(void);
void* QTSampleTableAddEntry(void);
void* QTSampleTableAddSampleDescription(void);
void* QTSampleTableAddSampleReferences(void);
void* QTSampleTableCopyDataRef(void);
void* QTSampleTableCopyMetaData(void);
void* QTSampleTableCopySampleDescription(void);
void* QTSampleTableCreateMutable(void);
void* QTSampleTableCreateMutableCopy(void);
void* QTSampleTableCreateMutableCopyFromRange(void);
void* QTSampleTableDecodeTimeToSampleNum(void);
void* QTSampleTableEntryIndexToSampleNum(void);
void* QTSampleTableEntryRangeToSampleNumRange(void);
void* QTSampleTableGetAny64BitDataOffsetsExist(void);
void* QTSampleTableGetAnyMatchingSampleFlagsExist(void);
void* QTSampleTableGetAnyNonZeroDisplayOffsetsExist(void);
void* QTSampleTableGetDataOffset(void);
void* QTSampleTableGetDataSizePerSample(void);
void* QTSampleTableGetDecodeDuration(void);
void* QTSampleTableGetDisplayOffset(void);
void* QTSampleTableGetEntriesDataOffsets(void);
void* QTSampleTableGetEntriesDataSizes(void);
void* QTSampleTableGetEntriesDecodeDurations(void);
void* QTSampleTableGetEntriesDisplayOffsets(void);
void* QTSampleTableGetEntriesNumbersOfSamples(void);
void* QTSampleTableGetEntriesPtr(void);
void* QTSampleTableGetEntriesSampleFlags(void);
void* QTSampleTableGetEntryDataOffset(void);
void* QTSampleTableGetEntryDataSize(void);
void* QTSampleTableGetEntryDecodeDuration(void);
void* QTSampleTableGetEntryDescriptionID(void);
void* QTSampleTableGetEntryDisplayOffset(void);
void* QTSampleTableGetEntryInfo(void);
void* QTSampleTableGetEntryNumberOfSamples(void);
void* QTSampleTableGetEntrySampleFlags(void);
void* QTSampleTableGetMinAndMaxDisplayOffsets(void);
void* QTSampleTableGetMinAndMaxRelativeDisplayTimes(void);
void* QTSampleTableGetNextAttributeChange(void);
void* QTSampleTableGetNumberOfEntries(void);
void* QTSampleTableGetNumberOfSamples(void);
void* QTSampleTableGetProperty(void);
void* QTSampleTableGetPropertyInfo(void);
void* QTSampleTableGetSampleDescriptionID(void);
void* QTSampleTableGetSampleFlags(void);
void* QTSampleTableGetTimeScale(void);
void* QTSampleTableGetTotalDecodeDuration(void);
void* QTSampleTableGetTypeID(void);
void* QTSampleTableRelease(void);
void* QTSampleTableReplaceEntries(void);
void* QTSampleTableReplaceRange(void);
void* QTSampleTableRetain(void);
void* QTSampleTableSampleNumRangeToDisplayTimeRange(void);
void* QTSampleTableSampleNumToDecodeTime(void);
void* QTSampleTableSampleNumToEntryIndex(void);
void* QTSampleTableSetDataRef(void);
void* QTSampleTableSetEntriesDataOffsets(void);
void* QTSampleTableSetEntriesDataSizes(void);
void* QTSampleTableSetEntriesDecodeDurations(void);
void* QTSampleTableSetEntriesDisplayOffsets(void);
void* QTSampleTableSetEntriesNumbersOfSamples(void);
void* QTSampleTableSetEntriesSampleFlags(void);
void* QTSampleTableSetEntryDataOffset(void);
void* QTSampleTableSetEntryDataSize(void);
void* QTSampleTableSetEntryDecodeDuration(void);
void* QTSampleTableSetEntryDescriptionID(void);
void* QTSampleTableSetEntryDisplayOffset(void);
void* QTSampleTableSetEntryInfo(void);
void* QTSampleTableSetEntryNumberOfSamples(void);
void* QTSampleTableSetEntrySampleFlags(void);
void* QTSampleTableSetNumberOfEntries(void);
void* QTSampleTableSetProperty(void);
void* QTSampleTableSetSampleDescription(void);
void* QTSampleTableSetTimeScale(void);
void* QTScheduledBandwidthRelease(void);
void* QTScheduledBandwidthRequest(void);
void* QTSecurityPolicyCanUseDataRef(void);
void* QTSecurityPolicyCanUseDataRefWithParentDataRef(void);
void* QTSecurityPolicyCanUseFile(void);
void* QTSecurityPolicyCreate(void);
void* QTSecurityPolicyCreateCopy(void);
void* QTSecurityPolicyGetProperty(void);
void* QTSecurityPolicyGetPropertyInfo(void);
void* QTSecurityPolicyGetTypeID(void);
void* QTSecurityPolicyRelease(void);
void* QTSecurityPolicyRetain(void);
void* QTSecurityPolicySetProperty(void);
void* QTSendMessageToObject(void);
void* QTSendToObject(void);
void* QTSetAtomData(void);
void* QTSetAtomID(void);
void* QTSetComponentProperty(void);
void* QTSetHandleSize(void);
void* QTSetMetaDataPropertyWithMessage(void);
void* QTSetMovieFileTypePublicHandle(void);
void* QTSetMoviePrivateInfo(void);
void* QTSetMovieProfileInformation(void);
void* QTSetMovieProperty(void);
void* QTSetObjectProperty(void);
void* QTSetPixMapHandleGammaLevel(void);
void* QTSetPixMapHandleRequestedGammaLevel(void);
void* QTSetPixMapHandleRowBytes(void);
void* QTSetPixMapPtrGammaLevel(void);
void* QTSetPixMapPtrRequestedGammaLevel(void);
void* QTSetPixMapPtrRowBytes(void);
void* QTSetProcessProperty(void);
void* QTSetPtrSize(void);
void* QTSetSampleMetaDataAssociation(void);
void* QTSetTrackProfileInformation(void);
void* QTSetTrackProperty(void);
void* QTShowSheetWindow(void);
void* QTSndNewChannel(void);
void* QTSoundDescriptionConvert(void);
void* QTSoundDescriptionCreate(void);
void* QTSoundDescriptionGetProperty(void);
void* QTSoundDescriptionGetPropertyInfo(void);
void* QTSoundDescriptionSetProperty(void);
void* QTStandardParameterDialogDoAction(void);
void* QTStartUsingPrivAPI(void);
void* QTStdDialogFilterProc(void);
void* QTStopMessagePropagation(void);
void* QTStopUsingPrivAPI(void);
void* QTStreamBasicDescriptionIsCanonical(void);
void* QTStreamBasicDescriptionIsMovieSafe(void);
void* QTStreamBasicDescriptionSetCanonical(void);
void* QTStreamBasicDescriptionSetMovieSafe(void);
void* QTStreamingQOSLogPause(void);
void* QTStreamingQOSLogPauseToBuffer(void);
void* QTStreamingQOSLogPlay(void);
void* QTSwapAtoms(void);
void* QTSyslogPrintAudioTimeStamp(void);
void* QTTIFFBuildExifDirectory(void);
void* QTTempNewHandle(void);
void* QTTextConvertBufferToHandle(void);
void* QTTextToNativeText(void);
void* QTTimeBaseGetProperty(void);
void* QTTimeBaseGetPropertyInfo(void);
void* QTTimeBaseSetProperty(void);
void* QTTrackStateCacheCreate(void);
void* QTTrackStateCacheRefresh(void);
void* QTTrackStateCacheRelease(void);
void* QTTrackStateCacheRetain(void);
void* QTTrackStateMediaDisplayTimeToSampleNum(void);
void* QTTrackStateMediaDisplayTimeToSampleTime(void);
void* QTTrackStateTrackTimeToMediaDisplayTime(void);
void* QTUIPanelLockNotifications(void);
void* QTUIPanelPostNotification(void);
void* QTUIPanelSendCommand(void);
void* QTUIPanelUnlockNotifications(void);
void* QTUninstallNextTaskNeededSoonerCallback(void);
void* QTUnlockContainer(void);
void* QTUnregisterAccessKey(void);
void* QTUpdateGWorld(void);
void* QTUpdateMovieProfileInformation(void);
void* QTUpdateTrackProfileInformation(void);
void* QTVCAddVisualContextPropertyListener(void);
void* QTVCAttributeChanged(void);
void* QTVCCopyDescription(void);
void* QTVCCopyImageForTime(void);
void* QTVCCopyPixelBufferOptions(void);
void* QTVCGetAttribute(void);
void* QTVCGetExpectedReadAhead(void);
void* QTVCGetVisualGraph(void);
void* QTVCInitialize(void);
void* QTVCInitializeOpenGLTextureContext(void);
void* QTVCInitializePixelBufferContext(void);
void* QTVCIsNewImageAvailable(void);
void* QTVCNewImageAvailable(void);
void* QTVCRemoveVisualContextPropertyListener(void);
void* QTVCReportError(void);
void* QTVCSetAttribute(void);
void* QTVCSetAttributeChangedCallback(void);
void* QTVCSetGenerateImageCallback(void);
void* QTVCSetGetAttributeCallback(void);
void* QTVCSetImageAvailableCallback(void);
void* QTVCSetIsNewImageAvailableCallback(void);
void* QTVCSetVisualGraph(void);
void* QTVCTask(void);
void* QTVRAnglesToCoord(void);
void* QTVRBeginUpdateStream(void);
void* QTVRCallInterceptedProc(void);
void* QTVRColumnToPan(void);
void* QTVRCoordToAngles(void);
void* QTVREnableFrameAnimation(void);
void* QTVREnableHotSpot(void);
void* QTVREnableTransition(void);
void* QTVREnableViewAnimation(void);
void* QTVREndUpdateStream(void);
void* QTVRGetAngularUnits(void);
void* QTVRGetAnimationSetting(void);
void* QTVRGetAvailableResolutions(void);
void* QTVRGetBackBufferMemInfo(void);
void* QTVRGetBackBufferSettings(void);
void* QTVRGetConstraintStatus(void);
void* QTVRGetConstraints(void);
void* QTVRGetControlSetting(void);
void* QTVRGetCurrentMouseMode(void);
void* QTVRGetCurrentNodeID(void);
void* QTVRGetCurrentViewDuration(void);
void* QTVRGetFieldOfView(void);
void* QTVRGetFrameAnimation(void);
void* QTVRGetFrameRate(void);
void* QTVRGetHotSpotRegion(void);
void* QTVRGetHotSpotType(void);
void* QTVRGetImagingProperty(void);
void* QTVRGetInteractionProperty(void);
void* QTVRGetMouseDownTracking(void);
void* QTVRGetMouseOverTracking(void);
void* QTVRGetNodeInfo(void);
void* QTVRGetNodeType(void);
void* QTVRGetPanAngle(void);
#if !__LP64__
typedef struct OpaqueQTVRInstance* QTVRInstance;
OSErr QTVRGetQTVRInstance(QTVRInstance* qtvr, Track qtvrTrack, MovieController mc);
#else
void* QTVRGetQTVRInstance(void);
#endif
void* QTVRGetQTVRTrack(void);
void* QTVRGetTiltAngle(void);
void* QTVRGetVRWorld(void);
void* QTVRGetViewAnimation(void);
void* QTVRGetViewCenter(void);
void* QTVRGetViewCurrentTime(void);
void* QTVRGetViewParameter(void);
void* QTVRGetViewRate(void);
void* QTVRGetViewState(void);
void* QTVRGetViewStateCount(void);
void* QTVRGetViewingLimits(void);
void* QTVRGetVisible(void);
void* QTVRGetVisibleHotSpots(void);
void* QTVRGoToNodeID(void);
void* QTVRInstallInterceptProc(void);
void* QTVRInteractionNudge(void);
void* QTVRMouseDown(void);
void* QTVRMouseEnter(void);
void* QTVRMouseLeave(void);
void* QTVRMouseStillDown(void);
void* QTVRMouseStillDownExtended(void);
void* QTVRMouseUp(void);
void* QTVRMouseUpExtended(void);
void* QTVRMouseWithin(void);
void* QTVRNudge(void);
void* QTVRPanToColumn(void);
void* QTVRPtToAngles(void);
void* QTVRPtToHotSpotID(void);
void* QTVRRefreshBackBuffer(void);
void* QTVRReplaceCursor(void);
void* QTVRRowToTilt(void);
void* QTVRSetAngularUnits(void);
void* QTVRSetAnimationSetting(void);
void* QTVRSetBackBufferImagingProc(void);
void* QTVRSetBackBufferPrefs(void);
void* QTVRSetConstraints(void);
void* QTVRSetControlSetting(void);
void* QTVRSetEnteringNodeProc(void);
void* QTVRSetFieldOfView(void);
void* QTVRSetFrameRate(void);
void* QTVRSetImagingProperty(void);
void* QTVRSetInteractionProperty(void);
void* QTVRSetLeavingNodeProc(void);
void* QTVRSetMouseDownTracking(void);
void* QTVRSetMouseOverHotSpotProc(void);
void* QTVRSetMouseOverTracking(void);
void* QTVRSetPanAngle(void);
void* QTVRSetPrescreenImagingCompleteProc(void);
void* QTVRSetTiltAngle(void);
void* QTVRSetTransitionProperty(void);
void* QTVRSetViewCenter(void);
void* QTVRSetViewCurrentTime(void);
void* QTVRSetViewParameter(void);
void* QTVRSetViewRate(void);
void* QTVRSetViewState(void);
void* QTVRSetVisible(void);
void* QTVRShowDefaultView(void);
void* QTVRTiltToRow(void);
void* QTVRTriggerHotSpot(void);
void* QTVRUpdate(void);
void* QTVRWrapAndConstrain(void);
void* QTVUAttributeChanged(void);
void* QTVUCreateInputVisualContext(void);
void* QTVUGenerateImage(void);
void* QTVUGetAttribute(void);
void* QTVUGetOutputVisualContext(void);
void* QTVUGetTrackingCallback(void);
void* QTVUGrabConfiguringMutex(void);
void* QTVUGrabProcessingMutex(void);
void* QTVUInitialize(void);
void* QTVUIsNewImageAvailable(void);
void* QTVUNewImageAvailable(void);
void* QTVUPortAddPropertyListener(void);
void* QTVUPortGetProperty(void);
void* QTVUPortGetPropertyInfo(void);
void* QTVUPortRemovePropertyListener(void);
void* QTVUPortSetProperty(void);
void* QTVUReleaseInputVisualContext(void);
void* QTVUReturnConfiguringMutex(void);
void* QTVUReturnProcessingMutex(void);
void* QTVUSetAttributeChangedCallback(void);
void* QTVUSetOutputVisualContext(void);
void* QTVUSetPassThruVisualContext(void);
void* QTVUSetTrackingCallback(void);
void* QTValidateAtomContainer(void);
void* QTValidateAudioChannelLayout(void);
void* QTVideoOutputBaseSetEchoPort(void);
void* QTVideoOutputBegin(void);
void* QTVideoOutputCopyIndAudioOutputDeviceUID(void);
void* QTVideoOutputCustomConfigureDisplay(void);
void* QTVideoOutputEnd(void);
void* QTVideoOutputGetClientName(void);
void* QTVideoOutputGetClock(void);
void* QTVideoOutputGetCurrentClientName(void);
void* QTVideoOutputGetDisplayMode(void);
void* QTVideoOutputGetDisplayModeList(void);
void* QTVideoOutputGetGWorld(void);
void* QTVideoOutputGetGWorldParameters(void);
void* QTVideoOutputGetIndImageDecompressor(void);
void* QTVideoOutputGetIndSoundOutput(void);
void* QTVideoOutputGetVideoOutputTransferCodecList(void);
void* QTVideoOutputPostSetEchoPort(void);
void* QTVideoOutputPreSetEchoPort(void);
void* QTVideoOutputRestoreState(void);
void* QTVideoOutputSaveState(void);
void* QTVideoOutputSetClientName(void);
void* QTVideoOutputSetDisplayMode(void);
void* QTVideoOutputSetEchoPort(void);
void* QTVisualContextAddPropertyListener(void);
void* QTVisualContextAttributeChanged(void);
void* QTVisualContextCopyImageForTime(void);
void* QTVisualContextCopyPixelBufferOptions(void);
void* QTVisualContextCreate(void);
void* QTVisualContextGetAttribute(void);
void* QTVisualContextGetExpectedReadAhead(void);
void* QTVisualContextGetProperty(void);
void* QTVisualContextGetPropertyInfo(void);
void* QTVisualContextGetTypeID(void);
void* QTVisualContextGetVisualGraph(void);
void* QTVisualContextIsNewImageAvailable(void);
void* QTVisualContextNewImageAvailable(void);
void* QTVisualContextRelease(void);
void* QTVisualContextRemovePropertyListener(void);
void* QTVisualContextRetain(void);
void* QTVisualContextSetAttribute(void);
void* QTVisualContextSetAttributeChangedCallback(void);
void* QTVisualContextSetGenerateImageCallback(void);
void* QTVisualContextSetGetAttributeCallback(void);
void* QTVisualContextSetImageAvailableCallback(void);
void* QTVisualContextSetIsNewImageAvailableCallback(void);
void* QTVisualContextSetProperty(void);
void* QTVisualContextSetVisualGraph(void);
void* QTVisualContextTask(void);
void* QTVisualGraphCreate(void);
void* QTVisualGraphGetTypeID(void);
void* QTVisualGraphGrabConfiguringMutex(void);
void* QTVisualGraphGrabProcessingMutex(void);
void* QTVisualGraphRelease(void);
void* QTVisualGraphRetain(void);
void* QTVisualGraphReturnConfiguringMutex(void);
void* QTVisualGraphReturnProcessingMutex(void);
void* QTWorkContextCopyForMediaContextID(void);
void* QTWorkContextCreate(void);
void* QTWorkContextGetProperty(void);
void* QTWorkContextGetPropertyInfo(void);
void* QTWorkContextGetReleaseInfoForCFType(void);
void* QTWorkContextGetReleaseInfoForHandle(void);
void* QTWorkContextGetReleaseInfoForQTCalloc(void);
void* QTWorkContextGetTypeID(void);
void* QTWorkContextGetValue(void);
void* QTWorkContextHasValue(void);
void* QTWorkContextRelease(void);
void* QTWorkContextRetain(void);
void* QTWorkContextSetProperty(void);
void* QTWorkContextSetValue(void);
void* QTrHandToHand(void);
void* QTsyscall(void);
void* QuadToQuadMatrix(void);
void* QueueSyncTask(void);
void* QueueSyncTaskOnTimeBaseThread(void);
void* QuickTimeExtensionLoaded(void);
void* RTPMPAddLeafSettings(void);
void* RTPMPDoUserDialog(void);
void* RTPMPFlush(void);
void* RTPMPGetInfo(void);
void* RTPMPGetMaxPacketDuration(void);
void* RTPMPGetMaxPacketSize(void);
void* RTPMPGetMediaType(void);
void* RTPMPGetPacketBuilder(void);
void* RTPMPGetPayloadRegistrationFromResource(void);
void* RTPMPGetSettings(void);
void* RTPMPGetSettingsAsText(void);
void* RTPMPGetSettingsIntoAtomContainerAtAtom(void);
void* RTPMPGetTimeBase(void);
void* RTPMPGetTimeScale(void);
void* RTPMPHasCharacteristic(void);
void* RTPMPIdle(void);
void* RTPMPInitialize(void);
void* RTPMPPreflightMedia(void);
void* RTPMPReset(void);
void* RTPMPSetInfo(void);
void* RTPMPSetLeafSettings(void);
void* RTPMPSetMaxPacketDuration(void);
void* RTPMPSetMaxPacketSize(void);
void* RTPMPSetMediaType(void);
void* RTPMPSetPacketBuilder(void);
void* RTPMPSetSampleData(void);
void* RTPMPSetSettings(void);
void* RTPMPSetSettingsFromAtomContainerAtAtom(void);
void* RTPMPSetTimeBase(void);
void* RTPMPSetTimeScale(void);
void* RTPPBAddPacketLiteralData(void);
void* RTPPBAddPacketRepeatedData(void);
void* RTPPBAddPacketSampleData(void);
void* RTPPBAddPacketSampleData64(void);
void* RTPPBAddRepeatPacket(void);
void* RTPPBBeginPacket(void);
void* RTPPBBeginPacketGroup(void);
void* RTPPBEndPacket(void);
void* RTPPBEndPacketGroup(void);
void* RTPPBGetCallback(void);
void* RTPPBGetInfo(void);
void* RTPPBGetPacketSequenceNumber(void);
void* RTPPBGetPacketTimeStampOffset(void);
void* RTPPBGetSampleData(void);
void* RTPPBReleaseRepeatedData(void);
void* RTPPBSetCallback(void);
void* RTPPBSetInfo(void);
void* RTPPBSetPacketSequenceNumber(void);
void* RTPPBSetPacketTimeStampOffset(void);
void* RTPPayloadMapGetDynamicMappingAsContainer(void);
void* RTPPayloadMapGetInfo(void);
void* RTPPayloadMapGetPayloadComponent(void);
void* RTPPayloadMapInitialize(void);
void* RTPPayloadMapSetDynamicMapping(void);
void* RTPPayloadMapSetDynamicMappingFromContainer(void);
void* RTPPayloadMapSetInfo(void);
void* RTPRssmAdjustPacketParams(void);
void* RTPRssmClearCachedPackets(void);
void* RTPRssmComputeChunkSize(void);
void* RTPRssmCopyDataToChunk(void);
void* RTPRssmDecrChunkRefCount(void);
void* RTPRssmFillPacketListParams(void);
void* RTPRssmGetCapabilities(void);
void* RTPRssmGetChunkAndIncrRefCount(void);
void* RTPRssmGetExtChunkAndIncrRefCount(void);
void* RTPRssmGetInfo(void);
void* RTPRssmGetPacketDensityFromPacket(void);
void* RTPRssmGetPayloadHeaderLength(void);
void* RTPRssmGetPayloadRegistrationFromResource(void);
void* RTPRssmGetStreamHandler(void);
void* RTPRssmGetTimeScale(void);
void* RTPRssmGetTimeScaleFromPacket(void);
void* RTPRssmHandleNewPacket(void);
void* RTPRssmHasCharacteristic(void);
void* RTPRssmIncrChunkRefCount(void);
void* RTPRssmInitialize(void);
void* RTPRssmNewStreamHandler(void);
void* RTPRssmReleasePacketList(void);
void* RTPRssmReset(void);
void* RTPRssmSendChunkAndDecrRefCount(void);
void* RTPRssmSendLostChunk(void);
void* RTPRssmSendPacketList(void);
void* RTPRssmSendStreamBufferRange(void);
void* RTPRssmSendStreamHandlerChanged(void);
void* RTPRssmSetCapabilities(void);
void* RTPRssmSetInfo(void);
void* RTPRssmSetPayloadHeaderLength(void);
void* RTPRssmSetSampleDescription(void);
void* RTPRssmSetStreamHandler(void);
void* RTPRssmSetTimeScale(void);
void* ReleaseQuickTimePreferences(void);
void* ReleaseQuickTimePreferencesForReading(void);
void* ReleaseQuickTimePreferencesForWriting(void);
void* RemoveCallBackFromTimeBase(void);
void* RemoveImageDescriptionExtension(void);
void* RemoveMovieApertureModeDimensions(void);
void* RemoveMovieExecuteWiredActionsProc(void);
void* RemoveMovieFromStorage(void);
void* RemoveMovieResource(void);
void* RemoveSoundDescriptionExtension(void);
void* RemoveTrackApertureModeDimensions(void);
void* RemoveUserData(void);
void* RemoveUserDataText(void);
void* ReplaceDSequenceImageDescription(void);
void* ReplyComponentMessage(void);
void* ResetComponentMessage(void);
void* RotateMatrix(void);
void* SCAddSpecial(void);
void* SCAsyncIdle(void);
void* SCAudioFillBuffer(void);
void* SCAudioInvokeLegacyCodecOptionsDialog(void);
void* SCAudioReset(void);
void* SCCompressImage(void);
void* SCCompressPicture(void);
void* SCCompressPictureFile(void);
void* SCCompressSequenceBegin(void);
void* SCCompressSequenceEnd(void);
void* SCCompressSequenceFrame(void);
void* SCCompressSequenceFrameAsync(void);
void* SCCopyCompressionSessionOptions(void);
void* SCCopySettingsAsCFString(void);
void* SCDefaultPictFileSettings(void);
void* SCDefaultPictHandleSettings(void);
void* SCDefaultPixMapSettings(void);
void* SCEvent(void);
void* SCGetBestDeviceRect(void);
void* SCGetCompressFlags(void);
void* SCGetCompressionExtended(void);
void* SCGetInfo(void);
void* SCGetSettingsAsAtomContainer(void);
void* SCGetSettingsAsText(void);
void* SCItem(void);
void* SCNewGWorld(void);
void* SCPanelCanRun(void);
void* SCPanelGetDITLForSize(void);
void* SCPanelGetDitl(void);
void* SCPanelGetSettings(void);
void* SCPanelInstall(void);
void* SCPanelSetEventFilter(void);
void* SCPanelSetSettings(void);
void* SCPanelValidateInput(void);
void* SCPositionDialog(void);
void* SCPositionRect(void);
void* SCRemove(void);
void* SCRequestImageSettings(void);
void* SCRequestSequenceSettings(void);
void* SCSetCompressFlags(void);
void* SCSetInfo(void);
void* SCSetSettingsFromAtomContainer(void);
void* SCSetTestImagePictFile(void);
void* SCSetTestImagePictHandle(void);
void* SCSetTestImagePixMap(void);
void* SCVideoConductSizeDialog(void);
void* SGAddExtendedFrameReference(void);
void* SGAddExtendedMovieData(void);
void* SGAddFrame(void);
void* SGAddFrameReference(void);
void* SGAddMovieData(void);
void* SGAddOutputDataRefToMedia(void);
void* SGAlignChannelRect(void);
void* SGAppendDeviceListToMenu(void);
void* SGChangedSource(void);
void* SGChannelGetCodecSettings(void);
void* SGChannelGetDataSourceName(void);
void* SGChannelGetPreferredClock(void);
void* SGChannelGetRequestedDataRate(void);
void* SGChannelPutPicture(void);
void* SGChannelSetCodecSettings(void);
void* SGChannelSetDataSourceName(void);
void* SGChannelSetRequestedDataRate(void);
void* SGCompressFrame(void);
void* SGCompressFrameComplete(void);
void* SGDisplayCompress(void);
void* SGDisplayCompressS(void);
void* SGDisplayFrame(void);
void* SGDisposeChannel(void);
void* SGDisposeDeviceList(void);
void* SGDisposeOutput(void);
void* SGGetAdditionalSoundRates(void);
void* SGGetAlignmentProc(void);
void* SGGetBufferInfo(void);
void* SGGetChannelBounds(void);
void* SGGetChannelClip(void);
void* SGGetChannelDeviceAndInputNames(void);
void* SGGetChannelDeviceList(void);
void* SGGetChannelInfo(void);
void* SGGetChannelMatrix(void);
void* SGGetChannelMaxFrames(void);
void* SGGetChannelPlayFlags(void);
void* SGGetChannelRefCon(void);
void* SGGetChannelSampleDescription(void);
void* SGGetChannelSettings(void);
void* SGGetChannelTimeBase(void);
void* SGGetChannelTimeScale(void);
void* SGGetChannelUsage(void);
void* SGGetChannelVolume(void);
void* SGGetCompressBuffer(void);
void* SGGetDataOutput(void);
void* SGGetDataOutputStorageSpaceRemaining(void);
void* SGGetDataOutputStorageSpaceRemaining64(void);
void* SGGetDataRate(void);
void* SGGetDataRef(void);
void* SGGetFlags(void);
void* SGGetFrameRate(void);
void* SGGetGWorld(void);
void* SGGetIndChannel(void);
void* SGGetInstrument(void);
void* SGGetLastMovieResID(void);
void* SGGetMaximumRecordTime(void);
void* SGGetMode(void);
void* SGGetMovie(void);
void* SGGetNextExtendedFrameReference(void);
void* SGGetNextFrameReference(void);
void* SGGetOutputDataReference(void);
void* SGGetOutputMaximumOffset(void);
void* SGGetOutputNextOutput(void);
void* SGGetPause(void);
void* SGGetPreferredPacketSize(void);
void* SGGetSettings(void);
void* SGGetSoundInputDriver(void);
void* SGGetSoundInputParameters(void);
void* SGGetSoundInputRate(void);
void* SGGetSoundRecordChunkSize(void);
void* SGGetSrcVideoBounds(void);
void* SGGetStorageSpaceRemaining(void);
void* SGGetStorageSpaceRemaining64(void);
void* SGGetTextReturnToSpaceValue(void);
void* SGGetTimeBase(void);
void* SGGetTimeRemaining(void);
void* SGGetUseScreenBuffer(void);
void* SGGetUserVideoCompressorList(void);
void* SGGetVideoBottlenecks(void);
void* SGGetVideoCompressor(void);
void* SGGetVideoCompressorType(void);
void* SGGetVideoDigitizerComponent(void);
void* SGGetVideoRect(void);
void* SGGrabCompressComplete(void);
void* SGGrabFrame(void);
void* SGGrabFrameComplete(void);
void* SGGrabPict(void);
void* SGHandleUpdateEvent(void);
void* SGIdle(void);
void* SGInitChannel(void);
void* SGInitialize(void);
void* SGNewChannel(void);
void* SGNewChannelFromComponent(void);
void* SGNewOutput(void);
void* SGPanelCanRun(void);
void* SGPanelEvent(void);
void* SGPanelGetDITLForSize(void);
void* SGPanelGetDitl(void);
void* SGPanelGetSettings(void);
void* SGPanelGetTitle(void);
void* SGPanelInstall(void);
void* SGPanelItem(void);
void* SGPanelRemove(void);
void* SGPanelSetEventFilter(void);
void* SGPanelSetGrabber(void);
void* SGPanelSetResFile(void);
void* SGPanelSetSettings(void);
void* SGPanelValidateInput(void);
void* SGPause(void);
void* SGPrepare(void);
void* SGRelease(void);
void* SGSetAdditionalSoundRates(void);
void* SGSetChannelBounds(void);
void* SGSetChannelClip(void);
void* SGSetChannelDevice(void);
void* SGSetChannelDeviceInput(void);
void* SGSetChannelMatrix(void);
void* SGSetChannelMaxFrames(void);
void* SGSetChannelOutput(void);
void* SGSetChannelPlayFlags(void);
void* SGSetChannelRefCon(void);
void* SGSetChannelSettings(void);
void* SGSetChannelSettingsStateChanging(void);
void* SGSetChannelUsage(void);
void* SGSetChannelVolume(void);
void* SGSetCompressBuffer(void);
void* SGSetDataOutput(void);
void* SGSetDataProc(void);
void* SGSetDataRef(void);
void* SGSetFlags(void);
void* SGSetFontName(void);
void* SGSetFontSize(void);
void* SGSetFrameRate(void);
void* SGSetGWorld(void);
void* SGSetInstrument(void);
void* SGSetJustification(void);
void* SGSetMaximumRecordTime(void);
void* SGSetOutputFlags(void);
void* SGSetOutputMaximumOffset(void);
void* SGSetOutputNextOutput(void);
void* SGSetPreferredPacketSize(void);
void* SGSetSettings(void);
void* SGSetSettingsSummary(void);
void* SGSetSoundInputDriver(void);
void* SGSetSoundInputParameters(void);
void* SGSetSoundInputRate(void);
void* SGSetSoundRecordChunkSize(void);
void* SGSetTextBackColor(void);
void* SGSetTextForeColor(void);
void* SGSetTextReturnToSpaceValue(void);
void* SGSetUseScreenBuffer(void);
void* SGSetUserVideoCompressorList(void);
void* SGSetVideoBottlenecks(void);
void* SGSetVideoCompressor(void);
void* SGSetVideoCompressorType(void);
void* SGSetVideoDigitizerComponent(void);
void* SGSetVideoRect(void);
void* SGSettingsDialog(void);
void* SGSortDeviceList(void);
void* SGSoundInputDriverChanged(void);
void* SGStartPreview(void);
void* SGStartRecord(void);
void* SGStop(void);
void* SGTransferFrameForCompress(void);
void* SGUpdate(void);
void* SGVideoDigitizerChanged(void);
void* SGVideoDisableDrawing(void);
void* SGVideoDrawGraphics(void);
void* SGVideoDrawVideo(void);
void* SGVideoEnableDrawing(void);
void* SGVideoStopDrawing(void);
void* SGWriteExtendedMovieData(void);
void* SGWriteMovieData(void);
void* SGWriteSamples(void);
void* SHDecodeIdle(void);
void* SHDerivedRenderIdle(void);
void* SHDerivedSetDimensions(void);
void* SHDerivedSetGWorld(void);
void* SHDerivedSetMatrix(void);
void* SHDerivedSetVisualContext(void);
void* SHDerivedSwitchOffVisualContext(void);
void* SHDispatchChunk(void);
void* SHDisposePtr(void);
void* SHDoneWithChunk(void);
void* SHGetClip(void);
void* SHGetClock(void);
void* SHGetCurrentChunk(void);
void* SHGetDimensions(void);
void* SHGetEmptyInterval(void);
void* SHGetEnable(void);
void* SHGetGWorld(void);
void* SHGetGraphicsMode(void);
void* SHGetIndChunk(void);
void* SHGetIndSubstreamHandler(void);
void* SHGetMatrix(void);
void* SHGetName(void);
void* SHGetNextStepTime(void);
void* SHGetNotificationProc(void);
void* SHGetNumChunks(void);
void* SHGetPicture(void);
void* SHGetPlayHints(void);
void* SHGetPresenting(void);
void* SHGetSendDataProc(void);
void* SHGetSoundOutputComponent(void);
void* SHGetStreamHandlerCapabilities(void);
void* SHGetStreamInfo(void);
void* SHGetTimeParameters(void);
void* SHGetVisualContext(void);
void* SHGetVolumes(void);
void* SHHasCharacteristic(void);
void* SHInitialize(void);
void* SHInvalidateRegion(void);
void* SHNewPtr(void);
void* SHPlayNow(void);
void* SHPreflightChunk(void);
void* SHPreflightHWMC(void);
void* SHRenderIdle(void);
void* SHReset(void);
void* SHRestartDispatchReason(void);
void* SHSampleDescriptionB2N(void);
void* SHSampleDescriptionN2B(void);
void* SHSetActiveSegment(void);
void* SHSetAdjustedPlayRate(void);
void* SHSetCapabilities(void);
void* SHSetClip(void);
void* SHSetDimensions(void);
void* SHSetDispatchReason(void);
void* SHSetEnable(void);
void* SHSetGWorld(void);
void* SHSetGraphicsMode(void);
void* SHSetMatrix(void);
void* SHSetMpegTimeBase(void);
void* SHSetNotificationProc(void);
void* SHSetPlayHints(void);
void* SHSetPresenting(void);
void* SHSetRate(void);
void* SHSetSendDataProc(void);
void* SHSetSoundOutputComponent(void);
void* SHSetStreamInfo(void);
void* SHSetTimeParameters(void);
void* SHSetVisualContext(void);
void* SHSetVolumes(void);
void* SHStartupHWMC(void);
void* SHSwitchOffVisualContext(void);
void* SHTeardownHWMC(void);
void* SSMusicValidateAtomicInstrument(void);
void* SampleNumToMediaDecodeTime(void);
void* SampleNumToMediaDisplayTime(void);
#if __LP64__
void* SampleNumToMediaTime(void);
#endif
void* ScaleMovieSegment(void);
void* ScaleTrackSegment(void);
void* ScalingCodecClientGetBlitterProc(void);
void* ScalingCodecClientGetYUVPtrsProc(void);
void* ScamFSRefFromOpenFile(void);
void* ScamFSSpecFromOpenFile(void);
void* SelectMovieAlternates(void);
void* SendComponentMessage(void);
void* SequenceFilterBegin(void);
void* SequenceFilterDoUserDialog(void);
void* SequenceFilterEnd(void);
void* SequenceFilterFeedSampleData(void);
void* SequenceFilterGetInputSampleInfo(void);
void* SequenceFilterGetOutputSampleInfo(void);
void* SequenceFilterGetSettingsAsAtomContainer(void);
void* SequenceFilterSetDataProc(void);
void* SequenceFilterSetInputSampleInfo(void);
void* SequenceFilterSetSettingsFromAtomContainer(void);
void* SetAutoTrackAlternatesEnabled(void);
void* SetCSequenceDataRateParams(void);
void* SetCSequenceFlushProc(void);
void* SetCSequenceFrameNumber(void);
void* SetCSequenceKeyFrameRate(void);
void* SetCSequencePreferredPacketSize(void);
void* SetCSequencePrev(void);
void* SetCSequenceQuality(void);
void* SetComponentPropertiesBulk(void);
void* SetComponentPropertyAsType(void);
void* SetCompressedPixMapInfo(void);
void* SetCursorNotifyRect(void);
void* SetDSequenceAccuracy(void);
void* SetDSequenceDataProc(void);
void* SetDSequenceFlags(void);
void* SetDSequenceMask(void);
void* SetDSequenceMatrix(void);
void* SetDSequenceMatte(void);
void* SetDSequenceNonScheduledDisplayDirection(void);
void* SetDSequenceNonScheduledDisplayTime(void);
void* SetDSequenceSrcRect(void);
void* SetDSequenceTimeCode(void);
void* SetDSequenceTransferMode(void);
void* SetImageDescriptionCTable(void);
void* SetMediaBoundaryTimes(void);
void* SetMediaDataHandler(void);
void* SetMediaDataRef(void);
void* SetMediaDataRefAttributes(void);
void* SetMediaDefaultDataRefIndex(void);
void* SetMediaDuration(void);
void* SetMediaHandler(void);
void* SetMediaInputMap(void);
void* SetMediaLanguage(void);
void* SetMediaPlayHints(void);
void* SetMediaPreferredChunkSize(void);
void* SetMediaPropertyAtom(void);
void* SetMediaQuality(void);
void* SetMediaSampleDescription(void);
void* SetMediaShadowSync(void);
void* SetMediaTimeScale(void);
void* SetMovieActiveSegment(void);
void* SetMovieAnchorDataRef(void);
void* SetMovieAudioBalance(void);
void* SetMovieAudioContext(void);
void* SetMovieAudioFade(void);
void* SetMovieAudioFrequencyMeteringNumBands(void);
void* SetMovieAudioGain(void);
void* SetMovieAudioMute(void);
void* SetMovieAudioVolumeMeteringEnabled(void);
#if __LP64__
void* SetMovieBox(void);
#else
void SetMovieBox(Movie movie, const Rect *boxRect);
#endif
void* SetMovieBufferGWorld(void);
void* SetMovieClipRgn(void);
void* SetMovieColorTable(void);
void* SetMovieCompositeBufferFlags(void);
void* SetMovieCoverProcs(void);
void* SetMovieDefaultDataRef(void);
void* SetMovieDisplayClipRgn(void);
void* SetMovieDrawingCompleteProc(void);
void SetMovieGWorld(Movie theMovie, CGrafPtr port, GDHandle gdh);
void* SetMovieLanguage(void);
void* SetMovieMasterClock(void);
void* SetMovieMasterTimeBase(void);
void* SetMovieMatrix(void);
void* SetMovieMovieControllerAssociationForIdleManager(void);
void* SetMovieParentTrack(void);
void* SetMoviePlayHints(void);
void* SetMoviePosterTime(void);
void SetMoviePreferredRate(Movie theMovie, Fixed rate);
#if __LP64__
void* SetMoviePreferredVolume(void);
#else
void SetMoviePreferredVolume(Movie theMovie, short volume);
#endif
void* SetMoviePreviewMode(void);
void* SetMoviePreviewTime(void);
void* SetMovieProgressProc(void);
void* SetMoviePropertyAtom(void);
void SetMovieRate(Movie theMovie, Fixed rate);
void* SetMovieSelection(void);
void* SetMovieTime(void);
void SetMovieTimeValue(Movie theMovie, TimeValue newtime);
void* SetMovieUseTrackForTimeTableCallBack(void);
void* SetMovieVideoOutput(void);
void* SetMovieVisualBrightness(void);
void* SetMovieVisualContext(void);
void* SetMovieVisualContrast(void);
void* SetMovieVisualHue(void);
void* SetMovieVisualSaturation(void);
void* SetMoviesErrorProc(void);
void* SetNamedComponentMessageParameter(void);
void* SetNamedComponentMessageParameters(void);
void* SetPosterBox(void);
void* SetQTContextProperty(void);
void* SetQuickTimePreference(void);
void* SetSequenceProgressProc(void);
void* SetSpriteProperty(void);
void* SetSpriteWorldClip(void);
void* SetSpriteWorldFlags(void);
void* SetSpriteWorldGraphicsMode(void);
void* SetSpriteWorldMatrix(void);
void* SetTimeBaseFlags(void);
void* SetTimeBaseMasterClock(void);
void* SetTimeBaseMasterTimeBase(void);
void* SetTimeBaseOffsetTimeBase(void);
void* SetTimeBasePrerollRate(void);
void* SetTimeBaseRate(void);
void* SetTimeBaseStartTime(void);
void* SetTimeBaseStopTime(void);
void* SetTimeBaseTime(void);
void* SetTimeBaseValue(void);
void* SetTimeBaseZero(void);
void* SetTrackAlternate(void);
void* SetTrackApertureModeDimensionsUsingSampleDescription(void);
void* SetTrackApertureModeDimensionsUsingTrack(void);
void* SetTrackAudioGain(void);
void* SetTrackAudioMute(void);
void* SetTrackAudioVolumeMeteringEnabled(void);
void* SetTrackClipRgn(void);
void* SetTrackDimensions(void);
void* SetTrackEnabled(void);
void* SetTrackGWorld(void);
void* SetTrackID(void);
void* SetTrackLayer(void);
void* SetTrackLoadSettings(void);
void* SetTrackMatrix(void);
void* SetTrackMatte(void);
#if !__LP64__
void SetTrackOffset(Track track, TimeValue movieOffsetTime);
#else
void* SetTrackOffset(void);
#endif
void* SetTrackPrecompositeFlags(void);
void* SetTrackPrecompositeFlagsWithMask(void);
void* SetTrackReference(void);
void* SetTrackSoundLocalizationSettings(void);
void* SetTrackUsage(void);
void* SetTrackVolume(void);
void* SetUserDataItem(void);
void* ShiftDown(void);
void* ShowMovieInformation(void);
void* ShowMoviePoster(void);
void* SizedDataHEqual(void);
void* SkewMatrix(void);
void* SkipAtom(void);
void* SpriteHitTest(void);
void* SpriteMediaCountImages(void);
void* SpriteMediaCountSprites(void);
void* SpriteMediaDisposeImage(void);
void* SpriteMediaDisposeSprite(void);
void* SpriteMediaGetActionVariable(void);
void* SpriteMediaGetActionVariableAsString(void);
void* SpriteMediaGetDisplayedSampleNumber(void);
void* SpriteMediaGetImageName(void);
void* SpriteMediaGetIndImageDescription(void);
void* SpriteMediaGetIndImageProperty(void);
void* SpriteMediaGetProperty(void);
void* SpriteMediaGetSpriteActionsForQTEvent(void);
void* SpriteMediaGetSpriteName(void);
void* SpriteMediaGetSpriteProperty(void);
void* SpriteMediaHitTestAllSprites(void);
void* SpriteMediaHitTestOneSprite(void);
void* SpriteMediaHitTestSprites(void);
void* SpriteMediaImageIDToIndex(void);
void* SpriteMediaImageIndexToID(void);
void* SpriteMediaNewImage(void);
void* SpriteMediaNewSprite(void);
void* SpriteMediaSetActionVariable(void);
void* SpriteMediaSetActionVariableToString(void);
void* SpriteMediaSetProperty(void);
void* SpriteMediaSetSpriteProperty(void);
void* SpriteMediaSpriteIDToIndex(void);
void* SpriteMediaSpriteIndexToID(void);
void* SpriteWorldHitTest(void);
void* SpriteWorldIdle(void);
void* StandardGetFilePreview(void);
void StartMovie(Movie theMovie);
void* StartUsingWarholResFile(void);
void* StdPix(void);
void StopMovie(Movie theMovie);
void* StopUsingWarholResFile(void);
void* SubAtom(void);
void* SubLeafAtom(void);
void* SubLeafAtomNoSkip(void);
#if !__LP64__
void SubtractTime(TimeRecord *dst, const TimeRecord *src);
#else
void* SubtractTime(void);
#endif
void* SuggestIntermediatePixelFormatForRecompression(void);
void* TCFrameNumberToTimeCode(void);
void* TCFrameNumberToTimeCodeCounter(void);
void* TCFrameNumberToTimeCodeTime(void);
void* TCGetCurrentFrameAndTimeCodeDef(void);
void* TCGetCurrentTimeCode(void);
void* TCGetDisplayOptions(void);
void* TCGetFrameAndTimeCodeDefAtTime(void);
void* TCGetSourceRef(void);
void* TCGetTimeCodeAtTime(void);
void* TCGetTimeCodeFlags(void);
void* TCSetDisplayOptions(void);
void* TCSetSourceRef(void);
void* TCSetTimeCodeFlags(void);
void* TCTimeCodeCounterToFrameNumber(void);
void* TCTimeCodeCounterToString(void);
void* TCTimeCodeTimeToFrameNumber(void);
void* TCTimeCodeTimeToString(void);
void* TCTimeCodeToFrameNumber(void);
void* TCTimeCodeToString(void);
void* TaskMovie(void);
void* TerminateQTS(void);
void* TextExportGetDisplayData(void);
void* TextExportGetSettings(void);
void* TextExportGetTimeFraction(void);
void* TextExportSetSettings(void);
void* TextExportSetTimeFraction(void);
void* TextMediaAddHiliteSample(void);
void* TextMediaAddTESample(void);
void* TextMediaAddTextSample(void);
void* TextMediaDrawRaw(void);
void* TextMediaFindNextText(void);
void* TextMediaFindNextTextCFString(void);
void* TextMediaGetMetrics(void);
void* TextMediaGetTextProperty(void);
void* TextMediaHiliteTextSample(void);
void* TextMediaRawIdle(void);
void* TextMediaRawSetup(void);
void* TextMediaSetTextProc(void);
void* TextMediaSetTextProperty(void);
void* TextMediaSetTextSampleData(void);
void* TrackCompositingChanged(void);
void* TrackIsActive(void);
void* TrackTimeToMediaDisplayTime(void);
#if !__LP64__
TimeValue TrackTimeToMediaTime(TimeValue value, Track track);
#else
void* TrackTimeToMediaTime(void);
#endif
void* TrackTimeToMediaTimePriv(void);
void* TransformFixedPoints(void);
void* TransformFixedRect(void);
void* TransformPoints(void);
void* TransformRect(void);
void* TransformRgn(void);
void* TranslateMatrixTo(void);
void* TrimImage(void);
void* TuneFlush(void);
#if __LP64__
void* TuneGetIndexedNoteChannel(void);
void* TuneGetNoteAllocator(void);
#endif
void* TuneGetPartMix(void);
void* TuneGetState(void);
#if __LP64__
void* TuneGetStatus(void);
void* TuneGetTimeBase(void);
void* TuneGetTimeScale(void);
void* TuneGetVolume(void);
void* TuneInstant(void);
void* TunePreroll(void);
void* TuneQueue(void);
#endif
void* TuneQueueWithSize(void);
void* TuneResume(void);
void* TuneSetBalance(void);
#if __LP64__
void* TuneSetHeader(void);
void* TuneSetHeaderWithSize(void);
void* TuneSetNoteChannels(void);
#endif
void* TuneSetPartMix(void);
void* TuneSetPartTranspose(void);
void* TuneSetSofter(void);
#if __LP64__
void* TuneSetSoundLocalization(void);
void* TuneSetTimeScale(void);
void* TuneSetVolume(void);
void* TuneStop(void);
#endif
void* TuneTask(void);
#if __LP64__
void* TuneUnroll(void);
#endif
void* TweenerDoTween(void);
void* TweenerInitialize(void);
void* TweenerReset(void);
void* TypeCoercionCoerceData(void);
void* UnsignedFixMulDiv(void);
void* UpdateLogFileCheck(void);
void* UpdateLogFileClose(void);
void* UpdateLogFileOpen(void);
void* UpdateLogFilePrintfGuts(void);
OSErr UpdateMovie(Movie theMovie);
void* UpdateMovieInStorage(void);
#if __LP64__
void* UpdateMovieResource(void);
#endif
void* UpdateRemapTable(void);
void* UseMovieEditState(void);
void* UseTrackEditState(void);
void* VDAddKeyColor(void);
void* VDCaptureStateChanging(void);
void* VDClearClipRgn(void);
void* VDCompressDone(void);
void* VDCompressOneFrameAsync(void);
void* VDCopyPreferredAudioDevice(void);
void* VDDone(void);
void* VDGetActiveSrcRect(void);
void* VDGetBlackLevelValue(void);
void* VDGetBrightness(void);
void* VDGetCLUTInUse(void);
void* VDGetClipState(void);
void* VDGetCompressionTime(void);
void* VDGetCompressionTypes(void);
void* VDGetContrast(void);
void* VDGetCurrentFlags(void);
void* VDGetDMADepths(void);
void* VDGetDataRate(void);
void* VDGetDeviceNameAndFlags(void);
void* VDGetDigitizerInfo(void);
void* VDGetDigitizerRect(void);
void* VDGetFieldPreference(void);
void* VDGetHue(void);
void* VDGetImageDescription(void);
void* VDGetInput(void);
void* VDGetInputColorSpaceMode(void);
void* VDGetInputFormat(void);
void* VDGetInputGammaRecord(void);
void* VDGetInputGammaValue(void);
void* VDGetInputName(void);
void* VDGetKeyColor(void);
void* VDGetKeyColorRange(void);
void* VDGetMaskPixMap(void);
void* VDGetMaskandValue(void);
void* VDGetMaxAuxBuffer(void);
void* VDGetMaxSrcRect(void);
void* VDGetNextKeyColor(void);
void* VDGetNumberOfInputs(void);
void* VDGetPLLFilterType(void);
void* VDGetPlayThruDestination(void);
void* VDGetPreferredClock(void);
void* VDGetPreferredImageDimensions(void);
void* VDGetPreferredTimeScale(void);
void* VDGetSaturation(void);
void* VDGetSharpness(void);
void* VDGetSoundInputDriver(void);
void* VDGetSoundInputSource(void);
void* VDGetTimeCode(void);
void* VDGetUniqueIDs(void);
void* VDGetVBlankRect(void);
void* VDGetVideoDefaults(void);
void* VDGetWhiteLevelValue(void);
void* VDGrabOneFrame(void);
void* VDGrabOneFrameAsync(void);
void* VDIIDCGetCSRData(void);
void* VDIIDCGetDefaultFeatures(void);
void* VDIIDCGetFeatures(void);
void* VDIIDCGetFeaturesForSpecifier(void);
void* VDIIDCSetCSRData(void);
void* VDIIDCSetFeatures(void);
void* VDPreflightDestination(void);
void* VDPreflightGlobalRect(void);
void* VDReleaseAsyncBuffers(void);
void* VDReleaseCompressBuffer(void);
void* VDResetCompressSequence(void);
void* VDSelectUniqueIDs(void);
void* VDSetBlackLevelValue(void);
void* VDSetBrightness(void);
void* VDSetClipRgn(void);
void* VDSetClipState(void);
void* VDSetCompression(void);
void* VDSetCompressionOnOff(void);
void* VDSetContrast(void);
void* VDSetDataRate(void);
void* VDSetDestinationPort(void);
void* VDSetDigitizerRect(void);
void* VDSetDigitizerUserInterrupt(void);
void* VDSetFieldPreference(void);
void* VDSetFrameRate(void);
void* VDSetHue(void);
void* VDSetInput(void);
void* VDSetInputColorSpaceMode(void);
void* VDSetInputGammaRecord(void);
void* VDSetInputGammaValue(void);
void* VDSetInputStandard(void);
void* VDSetKeyColor(void);
void* VDSetKeyColorRange(void);
void* VDSetMasterBlendLevel(void);
void* VDSetPLLFilterType(void);
void* VDSetPlayThruDestination(void);
void* VDSetPlayThruGlobalRect(void);
void* VDSetPlayThruOnOff(void);
void* VDSetPreferredImageDimensions(void);
void* VDSetPreferredPacketSize(void);
void* VDSetSaturation(void);
void* VDSetSharpness(void);
void* VDSetTimeBase(void);
void* VDSetWhiteLevelValue(void);
void* VDSetupBuffers(void);
void* VDUseSafeBuffers(void);
void* VDUseThisCLUT(void);
void* ValidateQuickTimeRegistration(void);
void* ValidateQuickTimeVersionRegistration(void);
void* VideoMediaGetCodecParameter(void);
void* VideoMediaGetDecompressor(void);
void* VideoMediaGetFlags(void);
void* VideoMediaGetGraphicsMode(void);
void* VideoMediaGetPerformanceStats(void);
void* VideoMediaGetStallCount(void);
void* VideoMediaGetStatistics(void);
void* VideoMediaResetStatistics(void);
void* VideoMediaSetCacheDebug(void);
void* VideoMediaSetCodecParameter(void);
void* VideoMediaSetDebug(void);
void* VideoMediaSetDecompressor(void);
void* VideoMediaSetFlags(void);
void* VideoMediaSetGraphicsMode(void);
void* VideoMediaSetPerformanceStats(void);
void* VideoMediaSetTimeOutMaximum(void);
void* VisualCompositorVUBeginConfiguration(void);
void* VisualCompositorVUCommitConfiguration(void);
void* WFAppend(void);
void* WFAppend64(void);
void* WFClose(void);
void* WFFlush(void);
void* WFGetEOF(void);
void* WFGetEOF64(void);
void* WFGetEOF64_priv(void);
void* WFOpen(void);
void* WFOpenRes(void);
void* WFOpenResWithFlags(void);
void* WFOpenUnicodeResWithFlags(void);
void* WFOpenUnicodeWithFlags(void);
void* WFOpenWithFlags(void);
void* WFOpen_priv(void);
void* WFRead(void);
void* WFRead64(void);
void* WFRead64WithFlags(void);
void* WFReadWithFlags(void);
void* WFResolveAlias(void);
void* WFWrite(void);
void* WFWrite64(void);
void* WFWrite64_priv(void);
void* WarholFSResolveAlias(void);
void* WarholFSResolveAlias2(void);
void* WarholFSResolveAlias2WithFlags(void);
void* WarholFSResolveAliasWithFlags(void);
void* WarholResolveAlias(void);
void* WarholResolveAlias2(void);
void* WarholResolveAlias2WithFlags(void);
void* WarholResolveAliasWithFlags(void);
void* WarholResolveAlias_priv(void);
void* XMLParseAddAttribute(void);
void* XMLParseAddAttributeAndValue(void);
void* XMLParseAddAttributeValueKind(void);
void* XMLParseAddElement(void);
void* XMLParseAddMultipleAttributes(void);
void* XMLParseAddMultipleAttributesAndValues(void);
void* XMLParseAddNameSpace(void);
void* XMLParseDataRef(void);
void* XMLParseDisposeXMLDoc(void);
void* XMLParseFile(void);
void* XMLParseGetDetailedParseError(void);
void* XMLParseSetCDataHandler(void);
void* XMLParseSetCharDataHandler(void);
void* XMLParseSetCommentHandler(void);
void* XMLParseSetEndDocumentHandler(void);
void* XMLParseSetEndElementHandler(void);
void* XMLParseSetEventParseRefCon(void);
void* XMLParseSetOffsetAndLimit(void);
void* XMLParseSetPreprocessInstructionHandler(void);
void* XMLParseSetStartDocumentHandler(void);
void* XMLParseSetStartElementHandler(void);
void* _DebugQTMLCreateMutex(void);
void* _DebugQTMLDestroyMutex(void);
void* _DebugQTMLGrabMutex(void);
void* _DebugQTMLReturnMutex(void);
void* _DebugQTMLTryGrabMutex(void);
void* _DebugQTVisualGraphGrabConfiguringMutex(void);
void* _DebugQTVisualGraphGrabProcessingMutex(void);
void* _DebugQTVisualGraphReturnConfiguringMutex(void);
void* _DebugQTVisualGraphReturnProcessingMutex(void);
void* _QTPrintMessage(void);
void* _QTPrintObjectTree(void);
void* _QTSetJavaThreadHook(void);
void* __QTInitializeGestaltValues(void);
void* findAtomByIDIgnoreAliases(void);
void* findAtomByIndexIgnoreAliases(void);
void* getAtomDataFlags(void);
void* getAtomSize(void);
void* icmGammaLevelIgnoringYCbCrMatrixDouble(void);
void* icmTestCopyFromPixelBufferToPixelBuffer(void);
void* isQTTraceEnabled(void);
void* privFindMediaPacketizer(void);
void* qtAppendColonString(void);
void* qtConvertDoubleToString(void);
void* qtCreateCannonicalFormat(void);
void* qtDoDrawPictureFile(void);
void* qtGetModKeys(void);
void* qtReplaceDialogItem(void);
void* qtSetItemFixed(void);
void* qtSetItemNumber(void);
void* qtSetItemText(void);
void* qtaddLogEntry(void);
void* qtrHandToHand(void);
void* qtsdebugf(void);
void* rPtrToHand(void);
void* rPurgeSpace(void);
void* rSndSoundManagerVersion(void);
void* setAtomAlias(void);
void* setAtomDataFlags(void);

#endif
