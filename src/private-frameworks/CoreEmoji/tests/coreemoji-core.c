/* Copyright (C) 2026 Darling Developers. Host unit test for the CoreFoundation-free core.
 * Build: cc -O2 -I../src ../src/CEMCore.c coreemoji-core.c -o coreemoji-core && ./coreemoji-core */
#include <stdio.h>
#include "CEMCore.h"

static int failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while (0)

static size_t match(const uint32_t* c, size_t n) { return CEMCoreMatchSequence(c, n); }
#define SEQ(...) (const uint32_t[]){ __VA_ARGS__ }, sizeof((uint32_t[]){ __VA_ARGS__ }) / 4

int main(void)
{
	CHECK(CEMCoreIsEmoji(0x1F600));
	CHECK(CEMCoreIsEmoji(0x00A9));
	CHECK(!CEMCoreIsEmoji('a'));
	CHECK(!CEMCoreIsEmoji(0x200D));
	CHECK(CEMCoreIsEmojiModifier(0x1F3FD));
	CHECK(CEMCoreIsEmojiModifierBase(0x1F44D));
	CHECK(CEMCoreIsEmojiPresentation(0x1F600));
	CHECK(!CEMCoreIsEmojiPresentation(0x00A9));

	CHECK(match(SEQ(0x1F600)) == 1);                          /* default-emoji char */
	CHECK(match(SEQ(0x00A9)) == 0);                           /* text-default, no VS16 */
	CHECK(match(SEQ(0x00A9, 0xFE0F)) == 2);                   /* presentation sequence */
	CHECK(match(SEQ(0x1F44D, 0x1F3FD)) == 2);                 /* modifier sequence */
	CHECK(match(SEQ('1', 0xFE0F, 0x20E3)) == 3);              /* keycap */
	CHECK(match(SEQ('1')) == 0);
	CHECK(match(SEQ(0x1F1EB, 0x1F1F7)) == 2);                 /* flag */
	CHECK(match(SEQ(0x1F1EB)) == 0);
	CHECK(match(SEQ(0x1F468, 0x200D, 0x1F469, 0x200D, 0x1F467)) == 5); /* ZWJ family */
	CHECK(match(SEQ(0x1F468, 0x200D)) == 1);                  /* dangling ZWJ not consumed */
	CHECK(match(SEQ(0x1F3F4, 0xE0067, 0xE0062, 0xE0065, 0xE006E, 0xE0067, 0xE007F)) == 7); /* tag */
	CHECK(match(SEQ(0x2764, 0x200D, 0x1F525)) == 3);          /* emoji_character elements, no VS16 */
	CHECK(match(SEQ(0x1F9D1, 0x200D, 0x2695)) == 3);
	CHECK(match(SEQ(0x1F600, 0xFE0E)) == 0);                  /* VS15: text style */
	CHECK(match(SEQ(0x1F468, 0x200D, 0x1F600, 0xFE0E)) == 1); /* text-style element ends the sequence */
	CHECK(match(SEQ(0x1F3F4, 0xE0067, 0xE0062)) == 1);        /* unterminated tag sequence */
	CHECK(match(SEQ(0x1F600, 'a')) == 1);
	CHECK(match(SEQ('a', 0x1F600)) == 0);

	printf(failures ? "FAIL: %d\n" : "PASS: CoreEmoji core\n", failures);
	return failures != 0;
}
