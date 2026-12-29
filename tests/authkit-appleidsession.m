// Copyright (C) 2026 Lubos Dolezel
//
// AKAppleIDSession as the Apple ID context of an NSURLSession, in a program that has no access to machine data. Observed on
// macOS 27.3. In Darling, run it without a configured anisette server.
//
// Only the question before a request (no response) is asked here. The answer to a response is not checked: what macOS does
// then is not known, and it could change the machine's registration with Apple, so do not add it to this test. Darling's
// answer is in authkit-anisette.m.
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <math.h>
#include <stdio.h>

@interface NSObject (AKAppleIDSession)
- (id)initWithIdentifier:(NSString *)identifier;
- (id)relevantHTTPStatusCodes;
- (NSDictionary *)appleIDHeadersForRequest:(NSURLRequest *)request;
- (void)URLSession:(NSURLSession *)session task:(NSURLSessionTask *)task
    getAppleIDHeadersForResponse:(NSHTTPURLResponse *)response
    completionHandler:(void (^)(BOOL, NSDictionary *))handler;
- (void)URLSession:(NSURLSession *)session task:(NSURLSessionTask *)task
    getAppleIDRequestOrHeadersForResponse:(NSHTTPURLResponse *)response
    completionHandler:(void (^)(BOOL, NSDictionary *, NSURLRequest *))handler;
@end

static int failures;

static void check(BOOL condition, const char *what)
{
    if (!condition) {
        fprintf(stderr, "FAIL: %s\n", what);
        failures++;
    }
}

// QUIRK: exactly these three fields are sent when there is no machine data.
static void checkHeaders(NSDictionary *headers, const char *what)
{
    NSSet *names = [NSSet setWithObjects:@"X-Apple-I-Client-Time", @"X-Apple-I-Locale", @"X-Apple-I-TimeZone", nil];
    NSDateFormatter *formatter = [[[NSDateFormatter alloc] init] autorelease];

    [formatter setLocale:[[[NSLocale alloc] initWithLocaleIdentifier:@"en_US_POSIX"] autorelease]];
    [formatter setTimeZone:[NSTimeZone timeZoneForSecondsFromGMT:0]];
    [formatter setDateFormat:@"yyyy-MM-dd'T'HH:mm:ss'Z'"];

    NSString *time = [headers objectForKey:@"X-Apple-I-Client-Time"];
    NSDate *date = time ? [formatter dateFromString:time] : nil;

    printf("checking %s\n", what);
    check([[NSSet setWithArray:[headers allKeys]] isEqual:names], "the header fields are time, locale and time zone");
    check(date != nil && fabs([date timeIntervalSinceNow]) < 5, "X-Apple-I-Client-Time is the time in UTC");
    check([[headers objectForKey:@"X-Apple-I-Locale"] isEqual:[[NSLocale currentLocale] localeIdentifier]],
          "X-Apple-I-Locale is the identifier of the current locale");
    check([[headers objectForKey:@"X-Apple-I-TimeZone"] isEqual:[[NSTimeZone localTimeZone] abbreviation]],
          "X-Apple-I-TimeZone is the abbreviation of the local time zone");
}

int main(void)
{
    @autoreleasepool {
        if (!dlopen("/System/Library/PrivateFrameworks/AuthKit.framework/AuthKit", RTLD_NOW)) {
            fprintf(stderr, "FAIL: cannot load AuthKit: %s\n", dlerror());
            return 1;
        }

        Class class = NSClassFromString(@"AKAppleIDSession");
        id session = [[[class alloc] initWithIdentifier:@"org.example.test"] autorelease];
        if (session == nil) {
            fprintf(stderr, "FAIL: cannot create an AKAppleIDSession\n");
            return 1;
        }

        id copy = [[session copy] autorelease];
        check(copy != session && [copy class] == class, "copy returns another object of the class");

        NSError *error = nil;
        NSData *archive = nil;
        check([class conformsToProtocol:@protocol(NSSecureCoding)] && [class supportsSecureCoding], "supports secure coding");
        if ([class conformsToProtocol:@protocol(NSSecureCoding)]) {
            archive = [NSKeyedArchiver archivedDataWithRootObject:session requiringSecureCoding:YES error:&error];
        }
        check(archive && [[NSKeyedUnarchiver unarchivedObjectOfClass:class fromData:archive error:&error] class] == class,
              "a secure archive contains an object of the class");

        // QUIRK: the list of status codes.
        NSSet *codes = [NSSet setWithObjects:@431, @433, @434, @435, @441, @442, @443, @444, nil];
        for (id object in [NSArray arrayWithObjects:session, copy, nil]) {
            id actual = [object relevantHTTPStatusCodes];
            check([actual isKindOfClass:[NSSet class]] && [actual isEqual:codes], "relevantHTTPStatusCodes");
        }

        NSURLRequest *request = [NSURLRequest requestWithURL:[NSURL URLWithString:@"https://example.com/"]];
        NSURLRequest *appleRequest = [NSURLRequest requestWithURL:[NSURL URLWithString:@"https://example.apple.com/"]];
        checkHeaders([session appleIDHeadersForRequest:request], "appleIDHeadersForRequest: with any host");
        checkHeaders([session appleIDHeadersForRequest:appleRequest], "appleIDHeadersForRequest: with a host of Apple");
        checkHeaders([session appleIDHeadersForRequest:nil], "appleIDHeadersForRequest: without a request");

        // The tasks are never resumed, so nothing is sent.
        NSURLSession *urlSession = [NSURLSession sessionWithConfiguration:[NSURLSessionConfiguration ephemeralSessionConfiguration]];
        for (NSURLRequest *each in [NSArray arrayWithObjects:request, appleRequest, nil]) {
            NSURLSessionTask *task = [urlSession dataTaskWithRequest:each];
            dispatch_semaphore_t done = dispatch_semaphore_create(0);
            dispatch_time_t limit = dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC);
            SEL headersMethod = @selector(URLSession:task:getAppleIDHeadersForResponse:completionHandler:);
            SEL requestMethod = @selector(URLSession:task:getAppleIDRequestOrHeadersForResponse:completionHandler:);

            if (![session respondsToSelector:headersMethod] || ![session respondsToSelector:requestMethod]) {
                check(NO, "implements the methods for NSURLSession");
                break;
            }
            [session URLSession:urlSession task:task getAppleIDHeadersForResponse:nil
                completionHandler:^(BOOL answer, NSDictionary *headers) {
                    check(answer, "the answer before a request is YES");
                    check(![NSThread isMainThread], "the answer does not come on the caller's thread");
                    checkHeaders(headers, "getAppleIDHeadersForResponse: before a request");
                    dispatch_semaphore_signal(done);
                }];
            check(dispatch_semaphore_wait(done, limit) == 0, "getAppleIDHeadersForResponse: answers");
            [session URLSession:urlSession task:task getAppleIDRequestOrHeadersForResponse:nil
                completionHandler:^(BOOL answer, NSDictionary *headers, NSURLRequest *replacement) {
                    check(answer, "the answer before a request is YES");
                    check(replacement == nil, "the request is not replaced");
                    checkHeaders(headers, "getAppleIDRequestOrHeadersForResponse: before a request");
                    dispatch_semaphore_signal(done);
                }];
            check(dispatch_semaphore_wait(done, limit) == 0, "getAppleIDRequestOrHeadersForResponse: answers");
        }
    }
    if (failures == 0) {
        printf("PASS: authkit-appleidsession\n");
    }
    return failures ? 1 : 0;
}
