/* Copyright (C) 2026 Lubos Dolezel */
/* A library that is not position independent: built with -mdynamic-no-pic, its code carries the addresses of its data. */
static int numbers[20000] = { 1, 2, 3, 4 };	/* wide enough for low halves on both sides of 0x8000 */
static int at_end = 77;
static const char text[] = "text of the library";

int textreloc_sum(void) { return numbers[0] + numbers[1] + numbers[2] + numbers[3]; }
int textreloc_store(int value) { numbers[12345] = value; at_end += value; return numbers[12345] + at_end; }
const int* textreloc_element(int i) { return &numbers[i]; }
const int* textreloc_far(void) { return &numbers[9000]; }
const char* textreloc_text(void) { return text; }
