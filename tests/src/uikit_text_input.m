/* Copyright (C) 2026 Lubos Dolezel
 *
 * UITextField and UITextView as models: defaults, editing through UIKeyInput,
 * the delegate, notifications and UITextInput positions.  Defaults and rects
 * were observed in a Mac Catalyst process on macOS 27.3. */
#import <UIKit/UIKit.h>
#include <stdio.h>

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); return 1; } } while (0)

/* Every UITextInputTraits member is answered and kept by all four classes. */
static int checkTraits(id<UITextInputTraits> t, BOOL searchBar)
{
	CHECK(t.autocapitalizationType == UITextAutocapitalizationTypeSentences);
	CHECK(t.autocorrectionType == (searchBar ? UITextAutocorrectionTypeNo : UITextAutocorrectionTypeDefault));
	CHECK(t.spellCheckingType == UITextSpellCheckingTypeDefault);
	CHECK(t.smartQuotesType == UITextSmartQuotesTypeDefault);
	CHECK(t.smartDashesType == UITextSmartDashesTypeDefault);
	CHECK(t.smartInsertDeleteType == UITextSmartInsertDeleteTypeDefault);
	CHECK(t.inlinePredictionType == UITextInlinePredictionTypeDefault);
	CHECK(t.mathExpressionCompletionType == UITextMathExpressionCompletionTypeDefault);
	CHECK(t.keyboardType == UIKeyboardTypeDefault);
	CHECK(t.keyboardAppearance == UIKeyboardAppearanceDefault);
	CHECK(t.returnKeyType == (searchBar ? UIReturnKeySearch : UIReturnKeyDefault));
	CHECK(t.enablesReturnKeyAutomatically == searchBar);
	CHECK(!t.secureTextEntry);
	CHECK(t.textContentType == nil);
	CHECK(t.passwordRules == nil);
	CHECK(t.writingToolsBehavior == UIWritingToolsBehaviorDefault);
	CHECK(t.allowedWritingToolsResultOptions == UIWritingToolsResultDefault);
	CHECK(t.allowsNumberPadPopover);

	t.autocapitalizationType = UITextAutocapitalizationTypeWords;
	t.autocorrectionType = UITextAutocorrectionTypeYes;
	t.spellCheckingType = UITextSpellCheckingTypeNo;
	t.smartQuotesType = UITextSmartQuotesTypeNo;
	t.smartDashesType = UITextSmartDashesTypeYes;
	t.smartInsertDeleteType = UITextSmartInsertDeleteTypeNo;
	t.inlinePredictionType = UITextInlinePredictionTypeNo;
	t.mathExpressionCompletionType = UITextMathExpressionCompletionTypeYes;
	t.keyboardType = UIKeyboardTypePhonePad;
	t.keyboardAppearance = UIKeyboardAppearanceLight;
	t.returnKeyType = UIReturnKeyDone;
	t.enablesReturnKeyAutomatically = !searchBar;
	t.textContentType = UITextContentTypeTelephoneNumber;
	t.passwordRules = [UITextInputPasswordRules passwordRulesWithDescriptor:@"minlength: 8;"];
	t.writingToolsBehavior = UIWritingToolsBehaviorNone;
	t.allowedWritingToolsResultOptions = UIWritingToolsResultPlainText;
	t.allowsNumberPadPopover = NO;

	CHECK(t.autocapitalizationType == UITextAutocapitalizationTypeWords);
	CHECK(t.autocorrectionType == UITextAutocorrectionTypeYes);
	CHECK(t.spellCheckingType == UITextSpellCheckingTypeNo);
	CHECK(t.smartQuotesType == UITextSmartQuotesTypeNo);
	CHECK(t.smartDashesType == UITextSmartDashesTypeYes);
	CHECK(t.smartInsertDeleteType == UITextSmartInsertDeleteTypeNo);
	CHECK(t.inlinePredictionType == UITextInlinePredictionTypeNo);
	CHECK(t.mathExpressionCompletionType == UITextMathExpressionCompletionTypeYes);
	CHECK(t.keyboardType == UIKeyboardTypePhonePad);
	CHECK(t.keyboardAppearance == UIKeyboardAppearanceLight);
	CHECK(t.returnKeyType == UIReturnKeyDone);
	CHECK(t.enablesReturnKeyAutomatically == !searchBar);
	CHECK([t.textContentType isEqualToString:UITextContentTypeTelephoneNumber]);
	CHECK([t.passwordRules.passwordRulesDescriptor isEqualToString:@"minlength: 8;"]);
	CHECK(t.writingToolsBehavior == UIWritingToolsBehaviorNone);
	CHECK(t.allowedWritingToolsResultOptions == UIWritingToolsResultPlainText);
	CHECK(!t.allowsNumberPadPopover);
	/* Not in the public Mac Catalyst headers, but answered there. */
	CHECK([(id)t respondsToSelector:NSSelectorFromString(@"conversationContext")]);
	CHECK([(id)t respondsToSelector:NSSelectorFromString(@"setConversationContext:")]);

	/* QUIRK: secure entry turns the typing aids off, and leaving it restores none. */
	t.smartQuotesType = UITextSmartQuotesTypeYes;
	t.allowsNumberPadPopover = YES;
	t.secureTextEntry = YES;
	t.secureTextEntry = NO;
	CHECK(t.autocapitalizationType == UITextAutocapitalizationTypeNone);
	CHECK(t.autocorrectionType == UITextAutocorrectionTypeNo);
	CHECK(t.spellCheckingType == UITextSpellCheckingTypeNo);
	CHECK(t.smartQuotesType == UITextSmartQuotesTypeNo);
	CHECK(t.smartDashesType == UITextSmartDashesTypeNo);
	CHECK(t.smartInsertDeleteType == UITextSmartInsertDeleteTypeNo);
	CHECK(t.inlinePredictionType == UITextInlinePredictionTypeNo);
	CHECK(t.mathExpressionCompletionType == UITextMathExpressionCompletionTypeNo);
	CHECK(!t.allowsNumberPadPopover);
	CHECK(t.writingToolsBehavior == UIWritingToolsBehaviorNone);
	CHECK(t.keyboardType == UIKeyboardTypePhonePad);
	t.autocorrectionType = UITextAutocorrectionTypeYes;
	CHECK(t.autocorrectionType == UITextAutocorrectionTypeYes);
	return 0;
}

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
		/* Only a view in a visible window can get the focus. */
		UIWindow *window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 300, 300)];
		[window addSubview:field];
		window.hidden = NO;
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

		for (UIView<UITextDraggable, UITextDroppable> *text in @[ [[UITextField alloc] init], [[UITextView alloc] init] ])
			CHECK(!text.textDragActive && !text.textDropActive && text.textDragDelegate == nil && text.textDropDelegate == nil);

		if (checkTraits([[UITextField alloc] init], NO) || checkTraits([[UITextView alloc] init], NO)
		    || checkTraits([[UISearchTextField alloc] init], NO) || checkTraits([[UISearchBar alloc] init], YES))
			return 1;
	}
	puts("PASS");
	return 0;
}
