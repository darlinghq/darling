#!/usr/bin/env python3
# Copyright (C) 2026 Lubos Dolezel
"""dying_server.py SOCKET PID SECONDS: when the process PID has ended, listens on SOCKET in its place for SECONDS, and closes
every connection without an answer."""
import os, select, socket, sys, time

path, pid, seconds = sys.argv[1], sys.argv[2], float(sys.argv[3])
listener = socket.socket(socket.AF_UNIX)
listener.bind(path + ".dying")
listener.listen(16)


def running():
    try:
        with open("/proc/%s/stat" % pid) as stat:
            return stat.read().rsplit(")", 1)[1].split()[0] != "Z"
    except OSError:
        return False


while running():
    time.sleep(0.002)
os.rename(path + ".dying", path)
end = time.monotonic() + seconds
closed = 0
while (left := end - time.monotonic()) > 0:
    if select.select([listener], [], [], left)[0]:
        listener.accept()[0].close()
        closed += 1
os.unlink(path)
print("dying_server: closed %d connections" % closed)
