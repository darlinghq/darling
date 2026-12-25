// Copyright (C) 2026 Lubos Dolezel
//
// Speech recognition on a system without recognition support: authorization is denied once asked for, no locale is
// supported and no recognizer can be created. Requests keep what the program sets.

#import <Foundation/Foundation.h>
#import <Speech/Speech.h>
#include <stdio.h>

static int failures;

static void expect(BOOL condition, const char *what)
{
    if (!condition) {
        printf("FAIL: %s\n", what);
        failures++;
    }
}

int main(void)
{
    @autoreleasepool {
        expect([SFSpeechRecognizer authorizationStatus] == SFSpeechRecognizerAuthorizationStatusNotDetermined,
              "the status is not determined before asking");

        dispatch_semaphore_t done = dispatch_semaphore_create(0);
        __block SFSpeechRecognizerAuthorizationStatus answer = -1;
        [SFSpeechRecognizer requestAuthorization:^(SFSpeechRecognizerAuthorizationStatus status) {
            answer = status;
            dispatch_semaphore_signal(done);
        }];
        expect(dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC)) == 0,
              "the handler is called");
        expect(answer == SFSpeechRecognizerAuthorizationStatusDenied, "the answer is denied");
        expect([SFSpeechRecognizer authorizationStatus] == SFSpeechRecognizerAuthorizationStatusDenied,
              "the status stays denied");

        expect([[SFSpeechRecognizer supportedLocales] count] == 0, "no locale is supported");
        expect([[SFSpeechRecognizer alloc] initWithLocale:[NSLocale localeWithLocaleIdentifier:@"en_US"]] == nil,
              "no recognizer for an unsupported locale");

        NSURL *url = [NSURL fileURLWithPath:@"/tmp/speech.wav"];
        SFSpeechURLRecognitionRequest *request = [[SFSpeechURLRecognitionRequest alloc] initWithURL:url];
        expect([request.URL isEqual:url], "the request keeps its URL");
        expect(request.shouldReportPartialResults, "partial results are reported by default");
        expect([[[SFSpeechAudioBufferRecognitionRequest alloc] init] shouldReportPartialResults],
              "the buffer request is a recognition request");
    }
    printf("%s: speech_recognizer_unavailable\n", failures ? "FAIL" : "PASS");
    return failures != 0;
}
