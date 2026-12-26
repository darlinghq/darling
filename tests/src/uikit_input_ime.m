// Copyright (C) 2026 Lubos Dolezel
//
// Composition with a real input method, run by tests/uikit_input.sh while fcitx5 serves the X server (XIM, the
// guest having XMODIFIERS=@im=fcitx) or the Wayland compositor (input method and text input protocols). The
// composition is QuickPhrase of fcitx5; its Unicode entry commits a character.
#import "uikit_input_common.h"

/* QuickPhrase of fcitx5, opened with Super+grave, keeps what is typed as the composition. */
static void compose(void)
{
	key(@"super", @"grave", 41);
	key(@"-", @"q", 16);
	key(@"-", @"j", 36);
}

static NSString *marked(id<UITextInput> input)
{
	UITextRange *range = input.markedTextRange;
	return range == nil ? @"" : [input textInRange:range];
}

static void composeInto(UIView<UITextInput> *input)
{
	M([input becomeFirstResponder];);
	pause_(1);
	compose();
	__block NSString *composition, *text;
	__block CGRect caret;
	M(composition = [marked(input) copy]; text = [[(id)input text] copy]; caret = [input caretRectForPosition:input.endOfDocument];);
	printf("composition '%s', text '%s'\n", composition.UTF8String, text.UTF8String);
	EXPECT(composition, @"qj");
	CHECK(caret.size.height > 0);
	/* Escape gives the composition up and leaves nothing behind. */
	key(@"-", @"Escape", 1);
	pause_(0.5);
	EXPECT(marked(input), @"");
	EXPECT([(id)input text], @"");

	/* The Unicode entry commits a character of no key. */
	key(@"ctrl+shift", @"u", 22);
	key(@"-", @"4", 5);
	key(@"-", @"e", 18);
	key(@"-", @"2", 3);
	key(@"-", @"d", 32);
	key(@"-", @"space", 57);
	pause_(0.5);
	EXPECT([(id)input text], @"中");
	EXPECT(marked(input), @"");
}

static void runTest(void)
{
	__block UITextField *field;
	__block UITextView *view;
	M(field = [[UITextField alloc] initWithFrame:CGRectMake(20, 40, 300, 30)];
	  field.autocorrectionType = UITextAutocorrectionTypeNo;
	  view = [[UITextView alloc] initWithFrame:CGRectMake(20, 90, 300, 100)];
	  view.autocorrectionType = UITextAutocorrectionTypeNo;
	  [testWindow.rootViewController.view addSubview:field];
	  [testWindow.rootViewController.view addSubview:view];);
	pause_(0.5);
	composeInto(field);
	composeInto(view);
}
