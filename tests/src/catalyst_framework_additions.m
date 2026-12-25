/* Copyright (C) 2026 Lubos Dolezel */

/* Classes and functions of Foundation, CoreData, CoreMedia, AVFAudio and WebKit, from their documented
 * contracts.  Build against the installed frameworks and run in the guest. */
#import <AVFAudio/AVFAudio.h>
#import <CoreData/CoreData.h>
#import <CoreMedia/CoreMedia.h>
#import <Foundation/Foundation.h>
#include <stdio.h>

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); return 1; } } while (0)

int main(void)
{
    @autoreleasepool {
        // Every resource is part of the bundle, so a request succeeds without an error.
        NSBundleResourceRequest *request = [[NSBundleResourceRequest alloc] initWithTags:[NSSet setWithObject:@"a"]];
        CHECK([request.tags containsObject:@"a"] && request.bundle == [NSBundle mainBundle]);
        dispatch_semaphore_t done = dispatch_semaphore_create(0);
        __block BOOL failed = YES;
        [request beginAccessingResourcesWithCompletionHandler:^(NSError *error) {
            failed = error != nil;
            dispatch_semaphore_signal(done);
        }];
        CHECK(dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC)) == 0 && !failed);
        [[NSBundle mainBundle] setPreservationPriority:0.5 forTags:[NSSet setWithObject:@"a"]];
        CHECK([[NSBundle mainBundle] preservationPriorityForTag:@"a"] == 0.5);

        NSBatchInsertRequest *insert = [[NSBatchInsertRequest alloc] initWithEntityName:@"Note"
                                                                                objects:@[@{@"title": @"t"}]];
        CHECK([insert.entityName isEqualToString:@"Note"] && insert.objectsToInsert.count == 1);
        CHECK(insert.requestType == NSBatchInsertRequestType);
        NSExpressionDescription *expression = [NSExpressionDescription new];
        expression.expression = [NSExpression expressionForKeyPath:@"title"];
        expression.expressionResultType = NSStringAttributeType;
        CHECK(expression.expressionResultType == NSStringAttributeType && expression.expression != nil);
        NSFetchIndexElementDescription *element = [[NSFetchIndexElementDescription alloc]
            initWithProperty:[NSAttributeDescription new] collationType:NSFetchIndexElementTypeBinary];
        NSFetchIndexDescription *index = [[NSFetchIndexDescription alloc] initWithName:@"byTitle" elements:@[element]];
        CHECK([index.name isEqualToString:@"byTitle"] && index.elements.count == 1);

        CMClockRef clock = NULL;
        CHECK(CMAudioClockCreate(NULL, &clock) == noErr && clock != NULL);
        CHECK(CMAudioClockCreate(NULL, NULL) == kCMClockError_MissingRequiredParameter);
        CFRelease(clock);

        CMSampleTimingInfo timing = { CMTimeMake(1, 100), CMTimeMake(3, 100), kCMTimeInvalid };
        size_t size = 4;
        CMSampleBufferRef buffer = NULL;
        CHECK(CMSampleBufferCreateReady(NULL, NULL, NULL, 8, 1, &timing, 1, &size, &buffer) == noErr);
        CHECK(CMSampleBufferIsValid(buffer) && CMSampleBufferGetTotalSampleSize(buffer) == 32);
        CHECK(CMTimeCompare(CMSampleBufferGetOutputPresentationTimeStamp(buffer), CMTimeMake(3, 100)) == 0);
        CFRelease(buffer);

        AVAudioApplication *audio = [AVAudioApplication sharedInstance];
        CHECK(!audio.inputMuted && audio.recordPermission == AVAudioApplicationRecordPermissionGranted);
        CHECK([audio setInputMuted:YES error:NULL] && audio.inputMuted);

        puts("PASS catalyst_framework_additions");
    }
    return 0;
}
