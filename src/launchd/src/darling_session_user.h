// Copyright (C) 2026 Lubos Dolezel
#ifndef LAUNCHD_DARLING_SESSION_USER_H
#define LAUNCHD_DARLING_SESSION_USER_H

#include <pwd.h>
#include <stdbool.h>
#include <string.h>
#include <strings.h>
#include <sys/types.h>

// The user of the container's login session.
//
// Darling runs one launchd, as root, for the whole container: it is the System session and also stands in for the
// user's Aqua and Background sessions, which on macOS have a launchd of their own running as the logged-in user. The
// prefix's account database holds root and the one account of the host user that started the container, created by
// the launcher with a uid of 500 or more like any login account (the service accounts are below 500). That account
// is the session's user: the agents of those sessions run as it, and launchctl loads its ~/Library/LaunchAgents.
//
// Fills *user with that account (its strings stay valid until the next getpw* call) and returns true, or returns
// false when there is none.
static inline bool darling_session_user(struct passwd *user)
{
	bool found = false;
	struct passwd *pw;
	setpwent();
	while ((pw = getpwent()) != NULL) {
		if (pw->pw_uid >= 500 && (!found || pw->pw_uid < user->pw_uid) && pw->pw_dir && pw->pw_dir[0] == '/') {
			*user = *pw;
			found = true;
		}
	}
	endpwent();
	// the entry is copied again by uid, as getpwent's buffer is reused by the calls above
	if (found && (pw = getpwuid(user->pw_uid)) != NULL) {
		*user = *pw;
	}
	return found;
}

// Whether a job of the session type is an agent of the user's session (Aqua or Background), which runs as the
// session's user, rather than a daemon of the System session
static inline bool darling_session_is_user_session(const char *name)
{
	return name != NULL && (strcasecmp(name, "Aqua") == 0 || strcasecmp(name, "Background") == 0);
}

#endif
