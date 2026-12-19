# SPDX-License-Identifier: GPL-3.0-only
# Runs ARGV on a pseudo terminal with an empty environment and prints its raw output and exit status: pty_run.py ARGV...
import os, pty, sys
pid, fd = pty.fork()
if pid == 0:
    os.execve(sys.argv[1], sys.argv[1:], {})
out = b""
while True:
    try:
        d = os.read(fd, 4096)
    except OSError:
        break
    if not d:
        break
    out += d
_, status = os.waitpid(pid, 0)
print(repr(out), os.waitstatus_to_exitcode(status))
