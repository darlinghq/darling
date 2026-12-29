// Copyright (C) 2026 Lubos Dolezel
//
// Text input in UITextField and UITextView with the mouse and keyboard of the window system, run by
// tests/uikit_input.sh. The expected behaviour was observed in Mac Catalyst apps on macOS 26.7.3.
#import "uikit_input_common.h"

/* The input method side of the window, AppKit's NSTextInputClient: where it is told the caret is, in the
 * window's content from the top left. */
static CGPoint inputMethodCaret(void)
{
	/* AppKit is not in this program's headers; the methods are called through their implementations. */
	id app = [NSClassFromString(@"NSApplication") valueForKey:@"sharedApplication"];
	NSObject *window = [app valueForKey:@"keyWindow"];
	NSObject *client = [window valueForKey:@"firstResponder"];
	SEL frameOf = NSSelectorFromString(@"frame"), contentOf = NSSelectorFromString(@"contentRectForFrameRect:"),
	    firstOf = NSSelectorFromString(@"firstRectForCharacterRange:actualRange:");
	CGRect (*frame)(id, SEL) = (CGRect (*)(id, SEL))[window methodForSelector:frameOf];
	CGRect (*content)(id, SEL, CGRect) = (CGRect (*)(id, SEL, CGRect))[window methodForSelector:contentOf];
	CGRect (*first)(id, SEL, NSRange, void *) = (CGRect (*)(id, SEL, NSRange, void *))[client methodForSelector:firstOf];
	CGRect caret = first(client, firstOf, NSMakeRange(0, 0), NULL);
	CGRect whole = content(window, contentOf, frame(window, frameOf));
	return CGPointMake(caret.origin.x - whole.origin.x, CGRectGetMaxY(whole) - CGRectGetMaxY(caret));
}

@interface Watcher : NSObject <UITextFieldDelegate> {
@public
	NSMutableString *asked;
}
@end
@implementation Watcher
- (BOOL)textField:(UITextField *)field shouldChangeCharactersInRange:(NSRange)range replacementString:(NSString *)string
{
	[asked appendFormat:@"{%lu,%lu}'%@'", (unsigned long)range.location, (unsigned long)range.length, string];
	return YES;
}
@end

static NSString *selection(id<UITextInput> text)
{
	UITextRange *range = text.selectedTextRange;
	return [NSString stringWithFormat:@"%ld..%ld",
		(long)[text offsetFromPosition:text.beginningOfDocument toPosition:range.start],
		(long)[text offsetFromPosition:text.beginningOfDocument toPosition:range.end]];
}

static UITextField *field(CGFloat y)
{
	UITextField *t = [[UITextField alloc] initWithFrame:CGRectMake(20, y, 300, 30)];
	t.font = [UIFont systemFontOfSize:17];
	t.autocorrectionType = UITextAutocorrectionTypeNo;
	t.spellCheckingType = UITextSpellCheckingTypeNo;
	t.autocapitalizationType = UITextAutocapitalizationTypeNone;
	t.smartInsertDeleteType = UITextSmartInsertDeleteTypeNo;
	[testWindow.rootViewController.view addSubview:t];
	return t;
}

static void fieldTests(void)
{
	__block UITextField *f, *other;
	__block Watcher *watcher;
	M(f = field(40); other = field(100); watcher = [Watcher new]; watcher->asked = [NSMutableString string];
	  f.delegate = watcher; f.text = @"alpha beta.gamma delta"; other.text = @"other";);
	pause_(0.3);
	__block CGFloat beta, gamma;
	M(NSDictionary *a = @{ NSFontAttributeName : f.font };
	  beta = [@"alpha be" sizeWithAttributes:a].width + 1; gamma = [@"alpha beta.gam" sizeWithAttributes:a].width + 1;);
	CGPoint inBeta = windowPoint(f, beta, 15), inGamma = windowPoint(f, gamma, 15), past = windowPoint(f, 290, 15);

	/* A click places the caret; two take a word, three everything; Shift extends. */
	click(inBeta, 1, @"-");
	M(CHECK(f.isFirstResponder););
	EXPECT(selection(f), @"8..8");
	click(inGamma, 1, @"-");
	EXPECT(selection(f), @"14..14");
	click(inBeta, 2, @"-");
	EXPECT(selection(f), @"6..10");
	click(inGamma, 2, @"-");
	EXPECT(selection(f), @"11..16");
	click(inBeta, 3, @"-");
	EXPECT(selection(f), @"0..22");
	click(inBeta, 1, @"-");
	click(inGamma, 1, @"shift");
	EXPECT(selection(f), @"8..14");
	click(past, 1, @"-");
	EXPECT(selection(f), @"22..22");
	drag(inBeta, inGamma);
	EXPECT(selection(f), @"8..14");

	/* Focus given by the program selects all of a field's text. */
	M([other becomeFirstResponder]; [f becomeFirstResponder];);
	pause_(0.3);
	EXPECT(selection(f), @"0..22");

	/* Keys. */
	UP(@"-");
	EXPECT(selection(f), @"0..0");
	RIGHT(@"alt");
	EXPECT(selection(f), @"5..5");
	RIGHT(@"alt");
	EXPECT(selection(f), @"10..10");
	LEFT(@"alt");
	EXPECT(selection(f), @"6..6");
	RIGHT(@"super");
	EXPECT(selection(f), @"22..22");
	LEFT(@"shift+alt");
	EXPECT(selection(f), @"17..22");
	LEFT(@"shift");
	EXPECT(selection(f), @"16..22");
	LEFT(@"shift+super");
	EXPECT(selection(f), @"0..22");
	DOWN(@"-");
	EXPECT(selection(f), @"22..22");
	/* Emacs keys.  Control-A stays Select All in Darling, so the line start is reached with Command-Left. */
	LEFT(@"super");
	EXPECT(selection(f), @"0..0");
	key(@"ctrl", @"f", 33);
	EXPECT(selection(f), @"1..1");
	key(@"ctrl", @"b", 48);
	EXPECT(selection(f), @"0..0");
	key(@"ctrl", @"e", 18);
	EXPECT(selection(f), @"22..22");
	LEFT(@"super");
	key(@"ctrl", @"d", 32);
	EXPECT(f.text, @"lpha beta.gamma delta");
	RIGHT(@"-");
	key(@"ctrl", @"t", 20);
	EXPECT(f.text, @"plha beta.gamma delta");
	EXPECT(selection(f), @"2..2");
	key(@"ctrl", @"k", 37);
	EXPECT(f.text, @"pl");

	/* Typing is one undo step, whole; the delegate is asked about the undo too. */
	M(f.text = @""; CHECK(!f.undoManager.canUndo););
	key(@"-", @"h", 35);
	key(@"-", @"i", 23);
	key(@"-", @"space", 57);
	key(@"-", @"t", 20);
	EXPECT(f.text, @"hi t");
	M(CHECK(f.undoManager.canUndo); CHECK([f.undoManager.undoActionName isEqualToString:@"Typing"]); [watcher->asked setString:@""];);
	key(@"super", @"z", 44);
	EXPECT(f.text, @"");
	EXPECT(watcher->asked, @"{0,4}''");
	key(@"super+shift", @"z", 44);
	EXPECT(f.text, @"hi t");
	EXPECT(selection(f), @"4..4");

	/* Cut, paste and their undo. */
	M(f.text = @"one two three";);
	LEFT(@"super");
	RIGHT(@"shift+alt");
	EXPECT(selection(f), @"0..3");
	key(@"super", @"x", 45);
	EXPECT(f.text, @" two three");
	EXPECT(UIPasteboard.generalPasteboard.string, @"one");
	M(CHECK([f.undoManager.undoActionName isEqualToString:@"Cut"]););
	RIGHT(@"super");
	key(@"super", @"v", 47);
	EXPECT(f.text, @" two threeone");
	M(CHECK([f.undoManager.undoActionName isEqualToString:@"Paste"]););
	key(@"super", @"z", 44);
	EXPECT(f.text, @" two three");
	key(@"super", @"z", 44);
	EXPECT(f.text, @"one two three");
	EXPECT(selection(f), @"0..3");
	key(@"super+shift", @"z", 44);
	EXPECT(f.text, @" two three");

	/* Moving the caret ends the typing step. */
	M(f.text = @"ab cd";);
	LEFT(@"super");
	key(@"-", @"x", 45);
	RIGHT(@"-");
	key(@"-", @"y", 21);
	EXPECT(f.text, @"xayb cd");
	key(@"super", @"z", 44);
	EXPECT(f.text, @"xab cd");

	/* Marked text is replaced by what commits it, as one undo step, and the input method is told where the caret is. */
	M(f.text = @"ab"; f.selectedTextRange = [f textRangeFromPosition:f.endOfDocument toPosition:f.endOfDocument];);
	M([f setMarkedText:@"ni" selectedRange:NSMakeRange(2, 0)];);
	__block CGPoint spot;
	__block CGRect caret;
	M(spot = inputMethodCaret(); caret = [f convertRect:[f caretRectForPosition:f.selectedTextRange.start] toView:nil];);
	CHECK(fabs(spot.x - caret.origin.x) < 2 && fabs(spot.y - caret.origin.y) < 40);
	M([f insertText:@"X"];);
	EXPECT(f.text, @"abX");
	key(@"super", @"z", 44);
	EXPECT(f.text, @"ab");

	/* With smart insert and delete, the default, cutting a whole word takes the space beside it and pasting one
	 * puts a space. */
	M(f.smartInsertDeleteType = UITextSmartInsertDeleteTypeDefault; f.text = @"one two three";);
	LEFT(@"super");
	RIGHT(@"shift+alt");
	key(@"super", @"x", 45);
	EXPECT(f.text, @"two three");
	RIGHT(@"super");
	key(@"super", @"v", 47);
	EXPECT(f.text, @"two three one");
	/* Part of a word goes as it is. */
	M(f.selectedTextRange = [f textRangeFromPosition:[f positionFromPosition:f.beginningOfDocument offset:4]
		toPosition:[f positionFromPosition:f.beginningOfDocument offset:6]];);
	key(@"-", @"BackSpace", 14);
	EXPECT(f.text, @"two ree one");

	/* Escape ends editing. */
	key(@"-", @"Escape", 1);
	M(CHECK(!f.isFirstResponder););
	M([f removeFromSuperview]; [other removeFromSuperview];);
}

static void viewTests(void)
{
	__block UITextView *v;
	M(v = [[UITextView alloc] initWithFrame:CGRectMake(20, 40, 300, 100)];
	  v.font = [UIFont systemFontOfSize:14];
	  v.autocorrectionType = UITextAutocorrectionTypeNo;
	  NSMutableString *s = [NSMutableString string];
	  for (int i = 0; i < 40; i++)
		  [s appendFormat:@"line %d text\n", i];
	  v.text = s;
	  [testWindow.rootViewController.view addSubview:v];);
	pause_(0.3);
	__block CGPoint word;
	M(CGRect caret = [v caretRectForPosition:[v positionFromPosition:v.beginningOfDocument offset:14]];
	  word = CGPointMake(caret.origin.x + 1, CGRectGetMidY(caret)););
	CGPoint inWord = windowPoint(v, word.x, word.y);
	click(inWord, 2, @"-");
	EXPECT(selection(v), @"12..16");
	click(inWord, 3, @"-");
	EXPECT(selection(v), @"12..23");

	M(v.selectedRange = NSMakeRange(3, 0); v.contentOffset = CGPointZero;);
	DOWN(@"-");
	EXPECT(selection(v), @"15..15");
	DOWN(@"alt");
	EXPECT(selection(v), @"23..23");
	DOWN(@"alt");
	EXPECT(selection(v), @"35..35");
	UP(@"alt");
	EXPECT(selection(v), @"24..24");

	/* Page Down and Up, End and Home move the view and leave the caret. */
	M(v.contentOffset = CGPointZero;);
	key(@"-", @"Next", 109);
	pause_(1);
	M(CHECK(fabs(v.contentOffset.y - 80) < 1););
	key(@"-", @"Prior", 104);
	pause_(1);
	M(CHECK(v.contentOffset.y == 0););
	key(@"-", @"End", 107);
	pause_(1);
	M(CHECK(v.contentOffset.y == v.contentSize.height - v.bounds.size.height););
	key(@"-", @"Home", 102);
	pause_(1);
	M(CHECK(v.contentOffset.y == 0););
	EXPECT(selection(v), @"24..24");

	DOWN(@"super");
	EXPECT(selection(v), @"510..510");
	UP(@"super");
	EXPECT(selection(v), @"0..0");

	/* Text typed here, undone. */
	key(@"-", @"q", 16);
	key(@"super", @"z", 44);
	M(CHECK([v.text hasPrefix:@"line 0"]););
	M([v removeFromSuperview];);
}

static void runTest(void)
{
	fieldTests();
	viewTests();
}
