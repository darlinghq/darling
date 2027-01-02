// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
#include "iigs_test.h"
#include "iigs_list_core.h"
#include "iigs_control_data.h"
#include "iigs_icon_data.h"

static uint32_t random_state = 0x2035221cu;

static uint32_t random_number(void)
{
	random_state ^= random_state << 13;
	random_state ^= random_state >> 17;
	random_state ^= random_state << 5;
	return random_state;
}

static bool compare_key(void *context, unsigned a, unsigned b, int *order)
{
	const struct iigs_list_view *list = context;
	*order = (int)iigs_list_member(list, a)[0] - (int)iigs_list_member(list, b)[0];
	return true;
}

static void contract(void)
{
	for (unsigned stride = 4; stride <= 20; stride += stride == 4 ? 1 : 15) {
		for (unsigned count_index = 0; count_index < 4; ++count_index) {
			const unsigned counts[] = {0, 1, 8, 32000};
			unsigned count = counts[count_index];
			size_t bytes = (size_t)count * stride;
			uint8_t *members = calloc(bytes + 2, 1);
			CHECK(members);
			struct iigs_list_view list = {.visible = 8, .respect_inactive = true};
			CHECK(iigs_list_span(&list, members + 1, bytes, count, stride) == (stride >= 5));
			if (stride == 4) {
				free(members);
				continue;
			}
			CHECK(iigs_list_scroll(&list, 100000) == (!count ? 0 : count > 8 ? count - 7 : 1));
			CHECK(!iigs_list_row(&list, 8));
			CHECK(iigs_list_set_first(&list, count) == count);
			CHECK(iigs_list_row(&list, 0) == count && !iigs_list_row(&list, 1));
			iigs_list_scroll(&list, 1);
			CHECK(!iigs_list_next(&list, 0) && !iigs_list_reset(&list));
			CHECK(!iigs_list_member(&list, UINT32_MAX));
			if (count) {
				iigs_list_member(&list, 1)[4] = IIGS_LIST_DISABLED | 3;
				CHECK(iigs_list_choose(&list, 1, IIGS_LIST_REPLACE));
				CHECK(iigs_list_member(&list, 1)[4] == (IIGS_LIST_SELECTED | IIGS_LIST_DISABLED | 3));
				CHECK(iigs_list_next(&list, 0) == 1 && !iigs_list_next(&list, 1) && iigs_list_reset(&list) == 1);
				CHECK(iigs_list_member(&list, 1)[4] == (IIGS_LIST_DISABLED | 3));
				iigs_list_member(&list, 1)[4] |= IIGS_LIST_INACTIVE;
				CHECK(!iigs_list_choose(&list, 1, IIGS_LIST_REPLACE));
				list.respect_inactive = false;
				CHECK(iigs_list_choose(&list, 1, IIGS_LIST_REPLACE));
			}
			for (unsigned i = 1; i <= count; ++i) {
				uint8_t *member = iigs_list_member(&list, i);
				member[0] = (uint8_t)(i % 7);
				iigs_write(member + 1, 2, i);
				if (stride > 5)
					memset(member + 5, (int)(i & 255), stride - 5);
			}
			CHECK(iigs_list_sort(&list, compare_key, NULL, &list));
			unsigned key = 0, index = 0;
			for (unsigned i = 1; i <= count; ++i) {
				uint8_t *member = iigs_list_member(&list, i);
				unsigned original = iigs_read(member + 1, 2);
				CHECK(member[0] > key || (member[0] == key && original > index));
				key = member[0];
				index = original;
				CHECK(key == original % 7);
				for (unsigned j = 5; j < stride; ++j)
					CHECK(member[j] == (uint8_t)original);
			}
			CHECK(!members[0] && !members[bytes + 1]);
			free(members);
		}
	}
	for (unsigned single = 0; single < 2; ++single) {
		for (unsigned mods = 0; mods < 4; ++mods) {
			uint8_t members[8][5] = {{0}};
			members[2][4] = IIGS_LIST_SELECTED;
			members[6][4] = IIGS_LIST_SELECTED;
			members[3][4] = IIGS_LIST_INACTIVE;
			members[4][4] = IIGS_LIST_DISABLED;
			struct iigs_list_view list = {.single = single, .respect_inactive = true};
			CHECK(iigs_list_span(&list, &members[0][0], sizeof(members), 8, 5));
			CHECK(iigs_list_choose(&list, 6, iigs_list_mode(&list, (mods & 1) != 0, (mods & 2) != 0)));
			unsigned mask = 0;
			for (unsigned i = 0; i < 8; ++i)
				mask |= (members[i][4] & IIGS_LIST_SELECTED ? 1u : 0u) << i;
			CHECK(mask == (single || !mods ? 0x20 : mods & 2 ? 0x64 : 0x34));
		}
	}
}

enum { ROWS = 42, STRIDE = 20 };

struct model {
	uint8_t key[ROWS], flags[ROWS];
	unsigned count, top, visible;
	bool single;
};

static void model_scroll(struct model *model, int to)
{
	int bottom = (int)model->count - (int)model->visible;
	if (!model->visible)
		--bottom;
	if (to > bottom + 1)
		to = bottom + 1;
	if (to < 1)
		to = 1;
	model->top = model->count ? (unsigned)to : 0;
}

static bool model_choose(struct model *model, unsigned row, unsigned mods)
{
	if (!row || row > model->count || model->flags[row - 1] & IIGS_LIST_INACTIVE)
		return false;
	if (model->single)
		mods = 0;
	if (mods & 2) {
		model->flags[row - 1] |= IIGS_LIST_SELECTED;
		return true;
	}
	unsigned low = row, high = row;
	if (mods & 1) {
		/* The click joins the first selected item, or the last if the click comes first. */
		for (unsigned i = 0; i < model->count; ++i) {
			if (model->flags[i] & IIGS_LIST_SELECTED) {
				if (i + 1 < row)
					low = i + 1;
				else
					for (unsigned j = i; j < model->count; ++j)
						if (model->flags[j] & IIGS_LIST_SELECTED)
							high = j + 1;
				break;
			}
		}
	}
	for (unsigned i = 0; i < model->count; ++i) {
		bool selected = i + 1 >= low && i + 1 <= high && !(model->flags[i] & IIGS_LIST_INACTIVE);
		model->flags[i] = (uint8_t)((model->flags[i] & 127) | (selected ? 128 : 0));
	}
	return true;
}

static bool model_arrow(struct model *model, int direction, unsigned mods)
{
	int row = direction < 0 ? (int)model->count : 1;
	for (unsigned i = 0; i < model->count; ++i) {
		if (model->flags[i] & IIGS_LIST_SELECTED) {
			row = (int)i + 1 + direction;
			if (direction < 0)
				break;
		}
	}
	for (; row > 0 && row <= (int)model->count; row += direction) {
		if (!model_choose(model, (unsigned)row, mods))
			continue;
		if (model->visible && (unsigned)row < model->top)
			model_scroll(model, row);
		else if (model->visible && (unsigned)row >= model->top + model->visible)
			model_scroll(model, row + 1 - (int)model->visible);
		return true;
	}
	return false;
}

static void model_sort(struct model *model)
{
	for (unsigned i = 1; i < model->count; ++i) {
		uint8_t key = model->key[i], flags = model->flags[i];
		unsigned j = i;
		while (j && model->key[j - 1] > key) {
			model->key[j] = model->key[j - 1];
			model->flags[j] = model->flags[j - 1];
			--j;
		}
		model->key[j] = key;
		model->flags[j] = flags;
	}
}

static void model_test(void)
{
	struct model model = {.visible = 7};
	struct iigs_list_view list = {.visible = 7, .respect_inactive = true};
	uint8_t entries[ROWS][STRIDE] = {{0}};
	CHECK(iigs_list_span(&list, &entries[0][0], sizeof(entries), 0, STRIDE));
	for (unsigned step = 0; step < 200000; ++step) {
		unsigned value = random_number(), mods = random_number() & 3;
		unsigned row = value % (model.count + 2);
		enum iigs_list_mode mode = iigs_list_mode(&list, (mods & 1) != 0, (mods & 2) != 0);
		switch (random_number() % 9) {
		case 0:
			CHECK(iigs_list_choose(&list, row, mode) == model_choose(&model, row, mods));
			break;
		case 1: {
			unsigned slot = value % (model.visible + 2);
			unsigned member = slot < model.visible && model.top && model.top + slot <= model.count ? model.top + slot : 0;
			CHECK(iigs_list_row(&list, slot) == member);
			CHECK(iigs_list_choose(&list, iigs_list_row(&list, slot), mode) == model_choose(&model, member, mods));
			break;
		}
		case 2: {
			int direction = value & 1 ? 1 : -1;
			CHECK(iigs_list_arrow(&list, direction, mode) == model_arrow(&model, direction, mods));
			break;
		}
		case 3:
			CHECK(iigs_list_sort(&list, compare_key, NULL, &list));
			model_sort(&model);
			break;
		case 4: {
			int to = (int)(value % 75) - 16;
			model_scroll(&model, to);
			iigs_list_scroll(&list, to);
			break;
		}
		case 5: {
			unsigned count = value % (ROWS + 1);
			for (unsigned i = model.count; i < count; ++i) {
				entries[i][0] = model.key[i] = (uint8_t)(random_number() % 11);
				entries[i][4] = model.flags[i] = (uint8_t)(random_number() & 0x6f);
			}
			model.count = count;
			CHECK(iigs_list_span(&list, &entries[0][0], sizeof(entries), count, STRIDE));
			model_scroll(&model, (int)model.top);
			iigs_list_scroll(&list, (int)list.first);
			break;
		}
		case 6: {
			unsigned expected = 0;
			for (unsigned i = 0; i < model.count; ++i)
				if (model.flags[i] & IIGS_LIST_SELECTED) {
					expected = i + 1;
					model.flags[i] &= 127;
					break;
				}
			CHECK(iigs_list_reset(&list) == expected);
			break;
		}
		case 7:
			list.single = model.single = (value & 1) != 0;
			break;
		case 8:
			list.visible = model.visible = value % 10;
			model_scroll(&model, (int)model.top);
			iigs_list_scroll(&list, (int)list.first);
			break;
		}
		CHECK(list.first == model.top && list.count == model.count && list.visible == model.visible);
		unsigned next = 0;
		for (unsigned i = 0; i < model.count; ++i) {
			CHECK(entries[i][0] == model.key[i] && entries[i][4] == model.flags[i]);
			if (model.flags[i] & IIGS_LIST_SELECTED) {
				CHECK(iigs_list_next(&list, next) == i + 1);
				next = i + 1;
			}
		}
		CHECK(!iigs_list_next(&list, next));
	}
}

struct fuzz_sort {
	struct machine *machine;
	struct iigs_list_binding binding;
	uint32_t address, bytes;
	unsigned comparisons, count, fail;
};

static bool fuzz_live(void *context)
{
	struct fuzz_sort *fuzz = context;
	uint32_t address;
	return iigs_list_bound(fuzz->machine->memory, fuzz->machine->mm, &fuzz->binding, fuzz->bytes, true, &address) && address == fuzz->address;
}

static bool fuzz_compare(void *context, unsigned a, unsigned b, int *order)
{
	struct fuzz_sort *fuzz = context;
	CHECK(a && a <= fuzz->count && b && b <= fuzz->count && ++fuzz->comparisons <= 8 * fuzz->count);
	if (fuzz->comparisons == fuzz->fail)
		CHECK(!iigs_mm_dispose(fuzz->machine->mm, fuzz->binding.handle));
	*order = (int)(random_number() % 3) - 1;
	return fuzz_live(fuzz);
}

static void fuzz_test(void)
{
	struct machine m = machine();
	unsigned valid_icons = 0, valid_lists = 0, valid_buttons = 0;
	for (unsigned step = 0; step < 12000; ++step) {
		unsigned length = random_number() % 84;
		uint8_t *data = malloc(length ? length : 1);
		CHECK(data);
		for (unsigned i = 0; i < length; ++i)
			data[i] = (uint8_t)random_number();
		uint32_t tag = step & 1 ? LIST_CONTROL : ICON_CONTROL;
		if (length > 22 && step % 3) {
			iigs_write(data, 2, step & 1 ? 14u + (step & 2 ? 1u : 0u) : 7u + step % 5);
			iigs_write(data + 0x0e, 4, tag);
			iigs_write(data + 0x14, 2, (step & 1 ? 0x1400u : 0x1000u) | step % 64);
		}
		if (length >= 16 && step % 5 == 0) {
			iigs_write(data + 2, 2, 4);
			iigs_write(data + 4, 2, 2);
			iigs_write(data + 6, 2, 3);
		}
		unsigned need = iigs_list_template_size(data, length);
		CHECK(!need || (need <= length && tag == LIST_CONTROL));
		valid_lists += need != 0;
		need = iigs_icon_template_size(data, length);
		CHECK(!need || (need <= length && tag == ICON_CONTROL));
		valid_buttons += need != 0;
		unsigned width, height;
		if (iigs_icon_layout(data, length, &width, &height)) {
			CHECK(8 + 2 * ((width + 1) / 2) * height <= length);
			++valid_icons;
		}
		struct iigs_list_view random_list = {0};
		uint8_t record[0x28];
		for (unsigned i = 0; i < sizeof(record); ++i)
			record[i] = (uint8_t)random_number();
		unsigned rows = iigs_read(record + 8, 2), stride = iigs_read(record + 26, 2);
		if (iigs_list_span(&random_list, data, length, rows, stride))
			CHECK(rows <= length / stride && stride >= 5);
		free(data);

		uint32_t handle;
		struct iigs_mm_block block;
		unsigned count = 2 + step % 53, bytes = count * 5;
		CHECK(!iigs_mm_allocate(m.mm, bytes + 2, m.id, 0, 0, &handle) && iigs_mm_info(m.mm, handle, &block));
		unsigned kind = step % 3;
		struct fuzz_sort fuzz = {.machine = &m, .count = count, .bytes = bytes, .fail = step % 7 == 0 ? 1 : 0};
		uint32_t ref = kind == LIST_FROM_POINTER ? block.address : kind == LIST_FROM_HANDLE ? handle : 0x111;
		CHECK(iigs_list_bind(m.mm, &fuzz.binding, kind, ref, handle));
		CHECK(iigs_list_bound(m.memory, m.mm, &fuzz.binding, bytes, true, &fuzz.address));
		uint8_t *members = m.memory->ram + fuzz.address;
		members[bytes] = 0x55;
		struct iigs_list_view list = {0};
		CHECK(iigs_list_span(&list, members, bytes, count, 5));
		for (unsigned i = 1; i <= count; ++i)
			iigs_write(iigs_list_member(&list, i), 4, i);
		CHECK(iigs_list_sort(&list, fuzz_compare, fuzz_live, &fuzz) == !fuzz.fail);
		CHECK(members[bytes] == 0x55);
		uint64_t seen = 0;
		for (unsigned i = 1; i <= count; ++i) {
			unsigned id = iigs_read(iigs_list_member(&list, i), 4);
			CHECK(id && id <= count && !(seen & (UINT64_C(1) << id)));
			seen |= UINT64_C(1) << id;
		}
		if (!fuzz.fail) {
			CHECK(!call(&m, 0x19, bytes - 1, handle, 0, 0, 0, NULL));
			CHECK(!fuzz_live(&fuzz));
			CHECK(!iigs_mm_dispose(m.mm, handle));
		}
		uint32_t replacement;
		CHECK(!iigs_mm_allocate(m.mm, bytes, m.id, 0, 0, &replacement));
		CHECK(!fuzz_live(&fuzz));
		CHECK(!iigs_mm_dispose(m.mm, replacement));
	}
	CHECK(valid_icons > 100 && valid_lists > 100 && valid_buttons > 100);
	struct iigs_list_binding raw;
	uint32_t address;
	CHECK(iigs_list_bind(m.mm, &raw, LIST_FROM_POINTER, IIGS_RAM_SIZE - 3, 0));
	CHECK(!iigs_list_bound(m.memory, m.mm, &raw, 5, false, &address));
	destroy(&m);
}

int main(int argc, char **argv)
{
	CHECK(argc == 2);
	if (!strcmp(argv[1], "contract"))
		contract();
	else if (!strcmp(argv[1], "model"))
		model_test();
	else if (!strcmp(argv[1], "fuzz"))
		fuzz_test();
	else
		CHECK(false);
	return 0;
}
