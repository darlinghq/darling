// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#ifndef DARLING_VOICESHORTCUTCLIENT_SHIM_H
#define DARLING_VOICESHORTCUTCLIENT_SHIM_H

#include <stdbool.h>

typedef const char * _Nonnull WFLogCategoryName __attribute__((swift_newtype(struct)));

extern const char * _Nonnull const WFLogSubsystem;
extern const WFLogCategoryName WFLogCategoryAutomatorMigration;
extern const WFLogCategoryName WFLogCategoryEditor;
extern const WFLogCategoryName WFLogCategoryFolders;
extern const WFLogCategoryName WFLogCategoryGeneral;
extern const WFLogCategoryName WFLogCategoryRunningState;
extern const WFLogCategoryName WFLogCategorySecurity;
extern const WFLogCategoryName WFLogCategoryTriggers;
extern const WFLogCategoryName WFLogCategoryWorkflowExecution;

// Implemented in libsystem_featureflags (re-exported by libSystem).
bool _os_feature_enabled_impl(const char * _Nonnull domain, const char * _Nonnull feature);

#endif
