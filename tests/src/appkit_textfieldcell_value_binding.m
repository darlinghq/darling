// NSTextFieldCell's documented value binding is backed by objectValue.
#import <AppKit/AppKit.h>
#include <stdio.h>

@interface ValueBindingModel : NSObject {
    NSString *_text;
}
- (NSString *)text;
- (void)setText:(NSString *)text;
@end

@implementation ValueBindingModel
- (void)dealloc {
    [_text release];
    [super dealloc];
}
- (NSString *)text { return _text; }
- (void)setText:(NSString *)text {
    if (_text == text || [_text isEqualToString:text])
        return;
    [text retain];
    [_text release];
    _text = text;
}
@end

static int failures;

static void expect(BOOL condition, NSString *message) {
    if (!condition) {
        printf("FAIL %s\n", [message UTF8String]);
        failures++;
    }
}

int main(void) {
    @autoreleasepool {
        ValueBindingModel *model = [[ValueBindingModel alloc] init];
        [model setText:@"initial"];
        NSTextFieldCell *cell = [[NSTextFieldCell alloc] initTextCell:@""];

        [cell bind:NSValueBinding toObject:model withKeyPath:@"text" options:nil];
        expect([[cell objectValue] isEqual:@"initial"],
               @"binding copies the model value into objectValue");

        [model setText:@"updated"];
        expect([[cell objectValue] isEqual:@"updated"],
               @"model changes update objectValue");

        [cell setObjectValue:@"edited"];
        expect([[model text] isEqual:@"edited"],
               @"cell edits update the bound model value");

        [cell unbind:NSValueBinding];
        [model setText:@"after unbind"];
        expect([[cell objectValue] isEqual:@"edited"],
               @"unbind stops model-to-cell updates");

        [cell release];
        [model release];
        printf(failures == 0 ? "PASS\n" : "FAIL\n");
        return failures == 0 ? 0 : 1;
    }
}
