/* Copyright (C) 2026 Lubos Dolezel
 *
 * UITextField and UITextView as models: defaults, editing through UIKeyInput,
 * the delegate, notifications and UITextInput positions.  Defaults and rects
 * were observed in a Mac Catalyst process on macOS 27.3. */
#import <UIKit/UIKit.h>
#include <stdio.h>

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); return 1; } } while (0)

@interface Delegate : NSObject <UITextFieldDelegate>
@property (nonatomic) int changes, begins, ends, returns;
@end

@implementation Delegate
- (void)textFieldDidBeginEditing:(UITextField *)field { self.begins++; }
- (void)textFieldDidEndEditing:(UITextField *)field { self.ends++; }
- (BOOL)textFieldShouldReturn:(UITextField *)field { self.returns++; return YES; }
- (BOOL)textField:(UITextField *)field shouldChangeCharactersInRange:(NSRange)range replacementString:(NSString *)string
{
	self.changes++;
	return ![string isEqualToString:@"!"];
}
@end

int main(void)
{
	@autoreleasepool {
		UITextField *field = [[UITextField alloc] initWithFrame:CGRectMake(0, 0, 200, 40)];
		CHECK([field.text isEqualToString:@""]);
		CHECK(field.font.pointSize == 17);
		CHECK(field.borderStyle == UITextBorderStyleNone);
		CHECK(field.textAlignment == NSTextAlignmentNatural);
		CHECK(field.autocapitalizationType == UITextAutocapitalizationTypeSentences);
		CHECK(!field.editing);
		CHECK(!field.hasText);
		CGRect bounds = CGRectMake(0, 0, 200, 40);
		field.borderStyle = UITextBorderStyleRoundedRect;
		CHECK(CGRectEqualToRect([field textRectForBounds:bounds], CGRectMake(7, 2, 186, 36)));
		CHECK(CGRectEqualToRect([field clearButtonRectForBounds:bounds], CGRectMake(176, 11, 19, 19)));

		Delegate *delegate = [[Delegate alloc] init];
		field.delegate = delegate;
		__block int notified = 0;
		id observer = [[NSNotificationCenter defaultCenter]
			addObserverForName:UITextFieldTextDidChangeNotification object:field queue:nil
				usingBlock:^(NSNotification *note) { notified++; }];
		field.text = @"ab";
		CHECK(notified == 0 && delegate.changes == 0);
		CHECK([field becomeFirstResponder]);
		CHECK(field.editing && delegate.begins == 1);
		/* Focus selects all of a field's text (observed on macOS 26.7.3); typing goes on at the end here. */
		CHECK([field offsetFromPosition:field.selectedTextRange.start toPosition:field.selectedTextRange.end] == 2);
		field.selectedTextRange = [field textRangeFromPosition:field.endOfDocument toPosition:field.endOfDocument];
		[field insertText:@"c"];
		CHECK([field.text isEqualToString:@"abc"] && notified == 1);
		[field insertText:@"!"];
		CHECK([field.text isEqualToString:@"abc"] && notified == 1);
		[field deleteBackward];
		CHECK([field.text isEqualToString:@"ab"]);

		CHECK([field offsetFromPosition:field.beginningOfDocument toPosition:field.endOfDocument] == 2);
		UITextRange *all = [field textRangeFromPosition:field.beginningOfDocument toPosition:field.endOfDocument];
		CHECK([[field textInRange:all] isEqualToString:@"ab"]);
		field.selectedTextRange = all;
		[field insertText:@"xy"];
		CHECK([field.text isEqualToString:@"xy"]);
		[field setMarkedText:@"q" selectedRange:NSMakeRange(1, 0)];
		CHECK(field.markedTextRange != nil);
		[field insertText:@"z"];
		CHECK([field.text isEqualToString:@"xyz"] && field.markedTextRange == nil);

		CHECK([field resignFirstResponder]);
		CHECK(!field.editing && delegate.ends == 1);
		[[NSNotificationCenter defaultCenter] removeObserver:observer];

		UITextView *view = [[UITextView alloc] initWithFrame:CGRectMake(0, 0, 200, 100)];
		CHECK(view.font == nil && [view.text isEqualToString:@""]);
		CHECK(view.editable && view.selectable);
		CHECK(view.textContainerInset.top == 8 && view.textContainerInset.left == 0);
		CHECK(view.textContainer.lineFragmentPadding == 5);
		view.text = @"hello";
		CHECK(view.selectedRange.location == 5 && view.selectedRange.length == 0);
		[view insertText:@"\nworld"];
		CHECK([view.text isEqualToString:@"hello\nworld"]);

		UISearchBar *bar = [[UISearchBar alloc] initWithFrame:CGRectMake(0, 0, 300, 56)];
		CHECK(!bar.showsCancelButton);
		CHECK([bar.searchTextField isKindOfClass:[UITextField class]]);
		bar.text = @"find";
		CHECK([bar.searchTextField.text isEqualToString:@"find"]);
	}
	puts("PASS");
	return 0;
}
