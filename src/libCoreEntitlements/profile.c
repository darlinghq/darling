/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-only
 */
#include "profile.h"

#include <string.h>

static bool string_allowed(const char* requested, const char* profile) {
	size_t length = strlen(profile);
	if (length && profile[length - 1] == '*') {
		return strncmp(requested, profile, length - 1) == 0;
	}
	return strcmp(requested, profile) == 0;
}

/*
 * An exact profile key takes precedence. Among wildcard keys, the longest matching prefix wins.
 * Legacy dictionaries can contain repeated keys, in which case the last occurrence is selected.
 */
static const struct ent_value* select_value(const struct ent_value* profile, const char* key) {
	const struct ent_value* exact = NULL;
	const struct ent_value* wildcard = NULL;
	size_t best_length = 0;

	for (size_t i = 0; i < profile->count; ++i) {
		const struct ent_member* member = &profile->members[i];
		if (strcmp(member->key, key) == 0) {
			exact = &member->value;
			continue;
		}

		size_t length = strlen(member->key);
		if (length >= best_length && length && member->key[length - 1] == '*' &&
		    strncmp(key, member->key, length - 1) == 0) {
			wildcard = &member->value;
			best_length = length;
		}
	}
	return exact ? exact : wildcard;
}

static bool value_allowed(const struct ent_value* requested, const struct ent_value* profile);

bool ce_profile_allows(const struct ent_value* requested, const struct ent_value* profile) {
	for (size_t i = 0; i < requested->count; ++i) {
		const struct ent_member* member = &requested->members[i];
		const struct ent_value* value = select_value(profile, member->key);
		if (!value || !value_allowed(&member->value, value)) {
			return false;
		}
	}
	return true;
}

static bool array_contains(const struct ent_value* profile, const struct ent_value* requested) {
	for (size_t i = 0; i < profile->count; ++i) {
		const struct ent_value* member = &profile->elements[i];
		if (member->kind != requested->kind) {
			continue;
		}
		switch (requested->kind) {
			case ENT_INT:
				if (requested->integer == member->integer) {
					return true;
				}
				break;
			case ENT_STRING:
				if (string_allowed(requested->string, member->string)) {
					return true;
				}
				break;
			case ENT_DICT:
				if (ce_profile_allows(requested, member)) {
					return true;
				}
				break;
			default:
				return false;
		}
	}
	return false;
}

static bool value_allowed(const struct ent_value* requested, const struct ent_value* profile) {
	if (profile->kind == ENT_STRING && strcmp(profile->string, "*") == 0) {
		return true;
	}

	switch (requested->kind) {
		case ENT_BOOL:
			return profile->kind == ENT_BOOL && requested->boolean == profile->boolean;
		case ENT_INT:
			if (profile->kind == ENT_ARRAY) {
				return array_contains(profile, requested);
			}
			return profile->kind == ENT_INT && requested->integer == profile->integer;
		case ENT_STRING:
			if (profile->kind == ENT_ARRAY) {
				return array_contains(profile, requested);
			}
			return profile->kind == ENT_STRING && string_allowed(requested->string, profile->string);
		case ENT_DICT:
			return profile->kind == ENT_DICT && ce_profile_allows(requested, profile);
		case ENT_ARRAY:
			if (profile->kind != ENT_ARRAY) {
				return false;
			}
			for (size_t i = 0; i < requested->count; ++i) {
				if (!array_contains(profile, &requested->elements[i])) {
					return false;
				}
			}
			return true;
	}
	return false;
}
