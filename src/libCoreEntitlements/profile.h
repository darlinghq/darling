/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-only
 */
#ifndef DARLING_CORE_ENTITLEMENTS_PROFILE_H
#define DARLING_CORE_ENTITLEMENTS_PROFILE_H

#include "../tools/entitlements/entitlements-der.h"

bool ce_profile_allows(const struct ent_value* requested, const struct ent_value* profile);

#endif
