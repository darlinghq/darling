#!/usr/bin/env python3
# Copyright (C) 2026 Darling contributors
#
# Host test: the daemons go on when the session bus refuses their match rules.
#
# usage: python3 tests/dbus-refused-match-rules.py [REPO_ROOT]
#
# The D-Bus parts of usernoted, settingsd and locationd are built natively against the host's libdbus-1. A bus limits the
# match rules of a connection (max_match_rules_per_connection); the private dbus-daemon of this test allows none.

import os
import shutil
import subprocess
import sys
import tempfile

root = sys.argv[1] if len(sys.argv) > 1 else os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
src = os.path.join(root, "src")

for tool in ("cc", "pkg-config", "dbus-daemon"):
    if shutil.which(tool) is None:
        print(f"SKIP: {tool} is not installed")
        sys.exit(0)

PROBE = r"""
#include "locationd_dbus.h"
#include "settingsd_dbus.h"
#include "usernoted_dbus.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <sys/prctl.h>
#include <sys/wait.h>
#include <unistd.h>

#define F(name) .name = dbus_##name
static const struct usernoted_dbus api = {
	F(connection_open_private), F(bus_register), F(bus_add_match), F(connection_close), F(connection_unref),
	F(connection_send_with_reply_and_block), F(message_new_method_call), F(message_unref), F(error_init),
	F(error_free), F(address_escape_value), F(free), .getenv = getenv,
};

/* Stands in for the portal: answers every call with an object path, which is all that a location session needs. */
static pid_t start_portal(const char *address)
{
	int ready[2];
	char byte;
	if (pipe(ready) != 0)
		return -1;
	pid_t pid = fork();
	if (pid == 0)
	{
		prctl(PR_SET_PDEATHSIG, SIGKILL);
		DBusConnection *c = dbus_connection_open_private(address, NULL);
		if (c == NULL || !dbus_bus_register(c, NULL)
			|| dbus_bus_request_name(c, "org.freedesktop.portal.Desktop", 0, NULL) != DBUS_REQUEST_NAME_REPLY_PRIMARY_OWNER
			|| write(ready[1], "r", 1) != 1)
			_exit(1);
		while (dbus_connection_read_write(c, -1))
		{
			DBusMessage *call;
			while ((call = dbus_connection_pop_message(c)) != NULL)
			{
				if (dbus_message_get_type(call) == DBUS_MESSAGE_TYPE_METHOD_CALL)
				{
					const char *path = "/session";
					DBusMessage *reply = dbus_message_new_method_return(call);
					dbus_message_append_args(reply, DBUS_TYPE_OBJECT_PATH, &path, DBUS_TYPE_INVALID);
					dbus_connection_send(c, reply, NULL);
					dbus_message_unref(reply);
				}
				dbus_message_unref(call);
			}
		}
		_exit(0);
	}
	close(ready[1]);
	return read(ready[0], &byte, 1) == 1 ? pid : -1;
}

int main(int argc, char **argv)
{
	int good = 0;
	if (strcmp(argv[1], "refused") == 0)
	{
		DBusError error = DBUS_ERROR_INIT;
		DBusConnection *c = dbus_connection_open_private(getenv("DBUS_SESSION_BUS_ADDRESS"), NULL);
		dbus_bus_register(c, NULL);
		dbus_bus_add_match(c, "type='signal'", &error);
		good = dbus_error_has_name(&error, DBUS_ERROR_LIMITS_EXCEEDED);
	}
	if (strcmp(argv[1], "usernoted") == 0)
	{
		DBusConnection *c = _UNHostDBusConnect(&api);
		good = c != NULL && !_UNHostDBusIsPortalAvailable(&api, c);
	}
	if (strcmp(argv[1], "settingsd") == 0)
		good = settingsd_dbus_init() == 0
			&& settingsd_dbus_read_appearance(NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL) == 0
			&& settingsd_dbus_process_messages(100, NULL) >= 0;
	if (strcmp(argv[1], "locationd") == 0)
	{
		pid_t portal = start_portal(getenv("DBUS_SESSION_BUS_ADDRESS"));
		good = portal > 0 && locationd_dbus_init(NULL, NULL) == LOCATIOND_BACKEND_PORTAL
			&& locationd_dbus_start(-1, 0, NULL, NULL, NULL, NULL) == 0;
		if (portal > 0)
		{
			kill(portal, SIGTERM);
			waitpid(portal, NULL, 0);
		}
	}
	return good ? 0 : 1;
}
"""

CONFIG = """<!DOCTYPE busconfig PUBLIC "-//freedesktop//DTD D-Bus Bus Configuration 1.0//EN"
 "http://www.freedesktop.org/standards/dbus/1.0/busconfig.dtd">
<busconfig>
  <type>session</type>
  <listen>unix:path={path}</listen>
  <policy context="default">
    <allow send_destination="*" eavesdrop="true"/>
    <allow eavesdrop="true"/>
    <allow own="*"/>
  </policy>
  <limit name="max_match_rules_per_connection">0</limit>
</busconfig>
"""

flags = subprocess.run(["pkg-config", "--cflags", "--libs", "dbus-1"], capture_output=True, text=True)
if flags.returncode != 0:
    print("SKIP: libdbus-1 development files are not installed")
    sys.exit(0)

failed = False
with tempfile.TemporaryDirectory(prefix="dbus-match-") as tmp:
    probe, config = os.path.join(tmp, "probe"), os.path.join(tmp, "bus.conf")
    with open(probe + ".c", "w") as f:
        f.write(PROBE)
    with open(config, "w") as f:
        f.write(CONFIG.format(path=os.path.join(tmp, "bus")))
    daemons = ("usernoted", "settingsd", "locationd")
    subprocess.run(["cc", "-std=gnu11", "-Wall", "-g", f"-I{src}/libdarlingdbus/include", *(f"-I{src}/{d}" for d in daemons),
                    probe + ".c", *(f"{src}/{d}/{d}_dbus.c" for d in daemons), f"{src}/libdarlingdbus/darling_dbus.c",
                    *flags.stdout.split(), "-ldl", "-lpthread", "-o", probe], check=True)
    bus = subprocess.Popen(["dbus-daemon", f"--config-file={config}", "--nofork", "--nopidfile", "--print-address"],
                           stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True)
    try:
        address = bus.stdout.readline().strip().split(",guid=")[0]
        env = dict(os.environ, DBUS_SESSION_BUS_ADDRESS=address)
        env.pop("DBUS_FATAL_WARNINGS", None)
        for case, text in [("refused", "the bus refuses a match rule")] + [(d, f"{d} goes on without them") for d in daemons]:
            run = subprocess.run([probe, case], capture_output=True, text=True, env=env, timeout=60)
            print(("PASS: " if run.returncode == 0 else f"FAIL ({run.returncode}): ") + text)
            if run.returncode != 0:
                failed = True
                print(run.stderr)
    finally:
        bus.terminate()
        bus.wait()

sys.exit(1 if failed else 0)
