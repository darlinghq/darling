// Copyright (C) 2026 Lubos Dolezel
//
// Input of the ctest ppc_nonascii_literals_fixture (ppc-nonascii-literals.py): the literals marked "found" must be
// reported, the others not (8 in all). Never compiled.
// A comment with @"“quoted”" and CFSTR("…") is not code.
/* nor is @"日本語" in a block comment */
static const char *plain = "plain C strings may have “anything”";
static const char quote = '"';
NSString *a = @"Don’t Save";                    // found
NSString *b = @"\u201c%@\u201d";                // found
CFStringRef c = CFSTR("Save…");                 // found
CFStringRef d = CFSTR ( "\xe2\x80\xa6" );       // found
NSString *e = @"ascii" " and “more”";           // found
NSString *f = @"\303\251";                      // found
CFStringRef g = CFSTR("x" "😀");                // found
NSString *l = @"ascii first, "
	@"then “quoted”";                           // found
NSString *h = @"ascii \x1b \t \" \\ \101";
NSString *i = DARLING_USTR("Don’t Save");
CFStringRef j = DARLING_CFSTR("Save…");
CFStringRef k = MY_CFSTR("…");
