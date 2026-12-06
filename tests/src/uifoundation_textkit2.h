// The TextKit 2 classes UIFoundation implements, as the public API documents them, for the tests. They are declared here
// because the SDK headers the tests are built with do not have them.
#import <AppKit/AppKit.h>
#import <CoreText/CoreText.h>

@interface NSTextElement : NSObject
- (instancetype)initWithTextContentManager:(NSTextContentManager *)textContentManager;
@property(assign) NSTextContentManager *textContentManager;
@property(retain) NSTextRange *elementRange;
@property(readonly) BOOL isRepresentedElement;
@end

@interface NSTextParagraph : NSTextElement
- (instancetype)initWithAttributedString:(NSAttributedString *)attributedString;
@property(readonly, copy) NSAttributedString *attributedString;
@property(readonly) NSTextRange *paragraphContentRange;
@property(readonly) NSTextRange *paragraphSeparatorRange;
@end

enum { NSTextContentManagerEnumerationOptionsReverse = 1 << 0 };

@interface NSTextContentManager (TestElements)
- (id<NSTextLocation>)enumerateTextElementsFromLocation:(id<NSTextLocation>)location
                                                options:(NSUInteger)options
                                             usingBlock:(BOOL (^)(NSTextElement *element))block;
- (NSArray *)textElementsForRange:(NSTextRange *)range;
@end

// A text location for tests: a character offset, as the content storage's own locations are.
static inline NSTextRange *testRange(NSTextContentStorage *storage, NSUInteger from, NSUInteger to)
{
    id<NSTextLocation> start = [storage locationFromLocation:[[storage documentRange] location] withOffset:from];
    id<NSTextLocation> end = [storage locationFromLocation:[[storage documentRange] location] withOffset:to];
    return [[[NSTextRange alloc] initWithLocation:start endLocation:end] autorelease];
}
static inline NSUInteger testOffset(NSTextContentStorage *storage, id<NSTextLocation> location)
{
    return (NSUInteger)[storage offsetFromLocation:[[storage documentRange] location] toLocation:location];
}
