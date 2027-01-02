/* Copyright (C) 2026 Lubos Dolezel */

/* Classes and functions of Foundation, CoreData, CoreMedia, AVFAudio and WebKit, Intents, BNNS and CFStream, from their documented
 * contracts.  Build against the installed frameworks and run in the guest. */
#import <AVFAudio/AVFAudio.h>
#import <Accelerate/Accelerate.h>
#import <CoreData/CoreData.h>
#import <CoreMedia/CoreMedia.h>
#import <Foundation/Foundation.h>
#import <Intents/Intents.h>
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

        // What is written to one stream of a bound pair is read from the other.
        CFReadStreamRef input = NULL;
        CFWriteStreamRef output = NULL;
        CFStreamCreateBoundPair(NULL, &input, &output, 4096);
        CHECK(input != NULL && output != NULL && CFReadStreamOpen(input) && CFWriteStreamOpen(output));
        UInt8 received[8] = { 0 };
        CHECK(CFWriteStreamWrite(output, (const UInt8 *)"bound", 5) == 5);
        CHECK(CFReadStreamRead(input, received, sizeof(received)) == 5 && memcmp(received, "bound", 5) == 0);
        CFWriteStreamClose(output);
        CHECK(CFReadStreamRead(input, received, sizeof(received)) == 0);
        CFReadStreamClose(input);
        CFRelease(input);
        CFRelease(output);

        // A column of a padded matrix copied into a dense one.
        float padded[8] = { 1, 2, -1, -1, 3, 4, -1, -1 }, dense[4] = { 0 };
        BNNSNDArrayDescriptor from = { .layout = BNNSDataLayoutRowMajorMatrix, .size = { 2, 2 }, .stride = { 1, 4 },
            .data = padded, .data_type = BNNSDataTypeFloat32 };
        BNNSNDArrayDescriptor to = from;
        to.data = dense;
        to.stride[1] = 0;
        CHECK(BNNSCopy(&to, &from, NULL) == 0 && dense[0] == 1 && dense[1] == 2 && dense[2] == 3 && dense[3] == 4);
        to.size[0] = 1;
        CHECK(BNNSCopy(&to, &from, NULL) != 0);

        INStartCallIntentResponse *response =
            [[INStartCallIntentResponse alloc] initWithCode:INStartCallIntentResponseCodeReady userActivity:nil];
        CHECK(response.code == INStartCallIntentResponseCodeReady);
        INSetMessageAttributeIntent *attribute = [[INSetMessageAttributeIntent alloc] initWithIdentifiers:@[@"m"]
                                                                                               attribute:1];
        INSetMessageAttributeIntent *copied = [attribute copy];
        CHECK([copied.identifiers isEqual:@[@"m"]] && copied.attribute == 1);
        CHECK([INPersonResolutionResult needsValue] != nil && [INExtension new] != nil);

        puts("PASS catalyst_framework_additions");
    }
    return 0;
}
