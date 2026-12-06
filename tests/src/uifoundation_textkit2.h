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

@interface NSTextLineFragment : NSObject
@property(readonly) NSAttributedString *attributedString;
@property(readonly) NSRange characterRange;
@property(readonly) CGRect typographicBounds;
@property(readonly) CGPoint glyphOrigin;
- (CGPoint)locationForCharacterAtIndex:(NSInteger)index;
- (void)drawAtPoint:(CGPoint)point inContext:(CGContextRef)context;
@end

@interface NSTextLayoutFragment : NSObject
- (instancetype)initWithTextElement:(NSTextElement *)textElement range:(NSTextRange *)rangeInElement;
@property(readonly, assign) NSTextLayoutManager *textLayoutManager;
@property(readonly) NSTextElement *textElement;
@property(readonly) NSTextRange *rangeInElement;
@property(readonly, copy) NSArray *textLineFragments;
@property(readonly) NSInteger state;
@property(readonly) CGRect layoutFragmentFrame;
@property(readonly) CGRect renderingSurfaceBounds;
@property(readonly) CGFloat leadingPadding;
@property(readonly) CGFloat trailingPadding;
@property(readonly) CGFloat topMargin;
@property(readonly) CGFloat bottomMargin;
- (void)invalidateLayout;
- (void)drawAtPoint:(CGPoint)point inContext:(CGContextRef)context;
@end

enum {
    NSTextLayoutFragmentEnumerationOptionsReverse = 1 << 0,
    NSTextLayoutFragmentEnumerationOptionsEnsuresLayout = 1 << 2,
    NSTextLayoutFragmentEnumerationOptionsEnsuresExtraLineFragment = 1 << 3,
};

@interface NSTextLayoutManager (TestLayoutFragments)
- (id<NSTextLocation>)enumerateTextLayoutFragmentsFromLocation:(id<NSTextLocation>)location
                                                       options:(NSUInteger)options
                                                    usingBlock:(BOOL (^)(NSTextLayoutFragment *layoutFragment))block;
- (NSTextLayoutFragment *)textLayoutFragmentForPosition:(CGPoint)position;
- (NSTextLayoutFragment *)textLayoutFragmentForLocation:(id<NSTextLocation>)location;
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

enum {
    NSTextLayoutManagerSegmentTypeStandard = 0,
    NSTextLayoutManagerSegmentTypeSelection = 1,
};
enum {
    NSTextLayoutManagerSegmentOptionsRangeNotRequired = 1 << 0,
    NSTextLayoutManagerSegmentOptionsMiddleFragmentsExcluded = 1 << 1,
    NSTextLayoutManagerSegmentOptionsHeadSegmentExtended = 1 << 2,
    NSTextLayoutManagerSegmentOptionsTailSegmentExtended = 1 << 3,
    NSTextLayoutManagerSegmentOptionsUpstreamAffinity = 1 << 4,
};

@interface NSTextLayoutManager (TestSegments)
- (void)enumerateTextSegmentsInRange:(NSTextRange *)textRange
                                type:(NSInteger)type
                             options:(NSUInteger)options
                          usingBlock:(BOOL (^)(NSTextRange *textSegmentRange, CGRect textSegmentFrame, CGFloat baselinePosition,
                                               NSTextContainer *textContainer))block;
@end

@interface NSTextLayoutManager (TestRenderingAttributes)
@property(copy) void (^renderingAttributesValidator)(NSTextLayoutManager *textLayoutManager, NSTextLayoutFragment *layoutFragment);
- (void)setRenderingAttributes:(NSDictionary *)renderingAttributes forTextRange:(NSTextRange *)textRange;
- (void)addRenderingAttribute:(NSString *)renderingAttribute value:(id)value forTextRange:(NSTextRange *)textRange;
- (void)removeRenderingAttribute:(NSString *)renderingAttribute forTextRange:(NSTextRange *)textRange;
- (void)enumerateRenderingAttributesFromLocation:(id<NSTextLocation>)location
                                         reverse:(BOOL)reverse
                                      usingBlock:(BOOL (^)(NSTextLayoutManager *textLayoutManager, NSDictionary *attributes,
                                                           NSTextRange *textRange))block;
- (void)invalidateRenderingAttributesForTextRange:(NSTextRange *)textRange;
@end

@class NSTextViewportLayoutController;
@protocol NSTextViewportLayoutControllerDelegate <NSObject>
- (CGRect)viewportBoundsForTextViewportLayoutController:(NSTextViewportLayoutController *)controller;
- (void)textViewportLayoutController:(NSTextViewportLayoutController *)controller
    configureRenderingSurfaceForTextLayoutFragment:(NSTextLayoutFragment *)textLayoutFragment;
@optional
- (void)textViewportLayoutControllerWillLayout:(NSTextViewportLayoutController *)controller;
- (void)textViewportLayoutControllerDidLayout:(NSTextViewportLayoutController *)controller;
@end

@interface NSTextViewportLayoutController : NSObject
- (instancetype)initWithTextLayoutManager:(NSTextLayoutManager *)textLayoutManager;
@property(readonly, assign) NSTextLayoutManager *textLayoutManager;
@property(assign) id<NSTextViewportLayoutControllerDelegate> delegate;
@property(readonly) CGRect viewportBounds;
@property(readonly, retain) NSTextRange *viewportRange;
- (void)layoutViewport;
- (CGFloat)relocateViewportToTextLocation:(id<NSTextLocation>)textLocation;
- (void)adjustViewportByVerticalOffset:(CGFloat)verticalOffset;
@end

@interface NSTextLayoutManager (TestViewport)
@property(readonly, retain) NSTextViewportLayoutController *textViewportLayoutController;
@end
