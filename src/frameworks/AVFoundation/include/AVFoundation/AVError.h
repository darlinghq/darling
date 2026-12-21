#import <Foundation/Foundation.h>

extern const NSErrorDomain AVFoundationErrorDomain;

typedef NS_ERROR_ENUM(AVFoundationErrorDomain, AVError) {
    AVErrorUnknown = -11800,
};

extern NSString *const AVErrorDeviceKey;
extern NSString *const AVErrorFileSizeKey;
extern NSString *const AVErrorMediaSubTypeKey;
extern NSString *const AVErrorMediaTypeKey;
extern NSString *const AVErrorTimeKey;
extern NSString *const AVErrorPIDKey;
extern NSString *const AVErrorRecordingSuccessfullyFinishedKey;
extern NSString *const AVErrorPresentationTimeStampKey;
extern NSString *const AVErrorPersistentTrackIDKey;
extern NSString *const AVErrorFileTypeKey;
