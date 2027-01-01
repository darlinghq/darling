// CFLAGS: -fobjc-arc -framework Foundation -framework Intents
// Guest test: INObject and INObjectResolutionResult behave as they do on macOS 26, also for subclasses like the ones
// Xcode generates for the custom types of an intent (News has such classes, so it needs both to start).
#import <Foundation/Foundation.h>
#import <Intents/Intents.h>
#include <stdio.h>

static int failures;
#define EXPECT(...) do { BOOL ok = (__VA_ARGS__); printf("%s line %d: %s\n", ok ? "PASS" : "FAIL", __LINE__, #__VA_ARGS__); failures += !ok; } while (0)

@interface Topic : INObject
@property (copy) NSString *extra;
@end
@implementation Topic
+ (BOOL)supportsSecureCoding { return YES; }
@end

// overrides the designated initializer: every other one has to go through it
@interface Counted : INObject
@property int calls;
@end
@implementation Counted
- (instancetype)initWithIdentifier:(NSString *)identifier displayString:(NSString *)displayString pronunciationHint:(NSString *)pronunciationHint
{
    if ((self = [super initWithIdentifier:identifier displayString:displayString pronunciationHint:pronunciationHint]))
        self.calls++;
    return self;
}
@end

// overrides the longest one with a call of the designated one, which must not come back here
@interface Longest : INObject
@property int calls;
@end
@implementation Longest
- (instancetype)initWithIdentifier:(NSString *)identifier displayString:(NSString *)displayString pronunciationHint:(NSString *)pronunciationHint subtitleString:(NSString *)subtitleString displayImage:(INImage *)displayImage
{
    if ((self = [self initWithIdentifier:identifier displayString:displayString pronunciationHint:pronunciationHint]))
        self.calls++;
    return self;
}
@end

@interface TopicResult : INObjectResolutionResult
@end
@implementation TopicResult
@end

static id coded(id object, Class class)
{
    NSError *error = nil;
    NSData *data = [NSKeyedArchiver archivedDataWithRootObject:object requiringSecureCoding:YES error:&error];
    id result = data ? [NSKeyedUnarchiver unarchivedObjectOfClass:class fromData:data error:&error] : nil;
    if (!result)
        printf("coding failed: %s\n", error.description.UTF8String);
    return result;
}

static INObject *object(NSString *identifier, NSString *name, NSString *hint)
{
    return [[INObject alloc] initWithIdentifier:identifier displayString:name pronunciationHint:hint];
}

int main(void)
{
    @autoreleasepool {
        INImage *image = [INImage imageNamed:@"pic"];
        INSpeakableString *alternative = [[INSpeakableString alloc] initWithSpokenPhrase:@"alt"];
        INObject *o = object(@"id", @"Name", @"neim");
        EXPECT([o.identifier isEqual:@"id"] && [o.displayString isEqual:@"Name"] && [o.pronunciationHint isEqual:@"neim"]);
        EXPECT(!o.subtitleString && !o.displayImage && !o.alternativeSpeakableMatches);
        EXPECT([o.spokenPhrase isEqual:@"Name"] && [o.vocabularyIdentifier isEqual:@"id"]);
        EXPECT([INObject conformsToProtocol:@protocol(INSpeakable)] && [INObject conformsToProtocol:@protocol(NSSecureCoding)]);
        EXPECT([INSpeakableString conformsToProtocol:@protocol(INSpeakable)] && !alternative.alternativeSpeakableMatches);
        EXPECT(![[INObject alloc] initWithIdentifier:@"id" displayString:@"Name"].pronunciationHint);
        INObject *sub = [[INObject alloc] initWithIdentifier:@"id" displayString:@"Name" subtitleString:@"Sub" displayImage:image];
        EXPECT([sub.subtitleString isEqual:@"Sub"] && sub.displayImage == image && !sub.pronunciationHint);
        INObject *full = [[INObject alloc] initWithIdentifier:@"id" displayString:@"Name" pronunciationHint:@"neim" subtitleString:@"Sub" displayImage:image];
        EXPECT([full.subtitleString isEqual:@"Sub"] && full.displayImage == image && [full.pronunciationHint isEqual:@"neim"]);

        // equality covers everything but the alternative matches; the hash only what cannot change
        INObject *same = object(@"id", @"Name", @"neim");
        EXPECT([o isEqual:same] && o.hash == same.hash);
        EXPECT(![o isEqual:object(@"x", @"Name", @"neim")] && ![o isEqual:object(@"id", @"x", @"neim")] && ![o isEqual:object(@"id", @"Name", @"x")]);
        EXPECT(![o isEqual:object(@"id", @"Name", nil)] && ![o isEqual:@"id"] && ![o isEqual:nil]);
        same.subtitleString = @"Sub";
        EXPECT(![o isEqual:same] && o.hash == same.hash);
        same.subtitleString = nil;
        same.displayImage = image;
        EXPECT(![o isEqual:same]);
        same.displayImage = nil;
        same.alternativeSpeakableMatches = @[alternative];
        EXPECT([o isEqual:same] && [same.alternativeSpeakableMatches.firstObject.spokenPhrase isEqual:@"alt"]);
        EXPECT([image isEqual:[INImage imageNamed:@"pic"]] && ![image isEqual:[INImage imageNamed:@"other"]]);

        // the strings and the array are copied, the object is not
        NSMutableString *text = [@"text" mutableCopy];
        INObject *kept = object(text, text, text);
        kept.subtitleString = text;
        [text appendString:@"!"];
        EXPECT([kept.identifier isEqual:@"text"] && [kept.displayString isEqual:@"text"] && [kept.pronunciationHint isEqual:@"text"] && [kept.subtitleString isEqual:@"text"]);
        NSMutableArray *matches = [@[alternative] mutableCopy];
        kept.alternativeSpeakableMatches = matches;
        [matches removeAllObjects];
        EXPECT(kept.alternativeSpeakableMatches.count == 1);
        EXPECT([full copy] == full);

        full.alternativeSpeakableMatches = @[alternative];
        INObject *decoded = coded(full, [INObject class]);
        EXPECT(decoded != full && [decoded isEqual:full]);
        EXPECT([decoded.displayImage isEqual:image] && [decoded.alternativeSpeakableMatches.firstObject.spokenPhrase isEqual:@"alt"]);
        INObject *bare = [[INObject alloc] initWithIdentifier:nil displayString:@""];
        EXPECT(!bare.identifier && !bare.vocabularyIdentifier && [coded(bare, [INObject class]) isEqual:bare]);

        Topic *topic = [[Topic alloc] initWithIdentifier:@"id" displayString:@"Name" pronunciationHint:@"neim"];
        topic.extra = @"e";
        EXPECT([topic class] == [Topic class] && [[topic copy] extra] == topic.extra);
        EXPECT([topic isEqual:o] && [o isEqual:topic]);
        Topic *decodedTopic = coded(topic, [Topic class]);
        EXPECT([decodedTopic class] == [Topic class] && [decodedTopic isEqual:topic] && !decodedTopic.extra);

        EXPECT([[Counted alloc] initWithIdentifier:@"id" displayString:@"Name"].calls == 1);
        EXPECT([[Counted alloc] initWithIdentifier:@"id" displayString:@"Name" subtitleString:@"Sub" displayImage:image].calls == 1);
        EXPECT([[Counted alloc] initWithIdentifier:@"id" displayString:@"Name" pronunciationHint:nil subtitleString:@"Sub" displayImage:image].calls == 1);
        EXPECT([[Longest alloc] initWithIdentifier:@"id" displayString:@"Name" pronunciationHint:nil subtitleString:@"Sub" displayImage:image].calls == 1);
        EXPECT([[Longest alloc] initWithIdentifier:@"id" displayString:@"Name" pronunciationHint:nil].calls == 0);

        EXPECT([INObjectResolutionResult superclass] == [INIntentResolutionResult class]);
        INObjectResolutionResult *success = [INObjectResolutionResult successWithResolvedObject:o];
        EXPECT([success class] == [INObjectResolutionResult class] && ![success isEqual:[INObjectResolutionResult successWithResolvedObject:o]]);
        EXPECT([[TopicResult successWithResolvedObject:topic] class] == [TopicResult class]);
        EXPECT([[TopicResult disambiguationWithObjectsToDisambiguate:@[topic]] class] == [TopicResult class]);
        EXPECT([[TopicResult confirmationRequiredWithObjectToConfirm:topic] class] == [TopicResult class]);
        EXPECT([[TopicResult needsValue] class] == [TopicResult class] && [[TopicResult unsupported] class] == [TopicResult class]);
        EXPECT([INObjectResolutionResult confirmationRequiredWithObjectToConfirm:nil] != nil);
        EXPECT([INObjectResolutionResult disambiguationWithObjectsToDisambiguate:@[]] == nil);
        INObject *none = nil;
        EXPECT([INObjectResolutionResult successWithResolvedObject:none] == nil);
        printf("%d failures\n", failures);
    }
    return failures ? 1 : 0;
}
