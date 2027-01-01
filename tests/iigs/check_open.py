# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Lubos Dolezel

"""check_open.py <command that runs open in the guest...>

Opens applications of the Apple IIgs and looks at the launcher's processes. They keep running until the test ends them. The
files are in a folder below the current one, which the guest sees under /Volumes/SystemRoot. Exits with 77 without a display."""

import os
import signal
import subprocess
import sys
import tempfile
import time
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import launcher_programs

WAITS = "Tries the disk and waits,B30000"
failed = 0


def launchers(folder):
	"""The arguments of each launcher that runs a program of the folder, by process"""
	found = {}
	for entry in Path("/proc").iterdir():
		if entry.name.isdigit():
			try:
				line = (entry / "cmdline").read_bytes().decode(errors="replace").rstrip("\0").split("\0")
			except OSError:
				continue
			at = [i for i, part in enumerate(line) if part.endswith("/LaunchIIgsApp")]
			if at and any(part.startswith(folder) for part in line):
				found[int(entry.name)] = line[at[-1] + 1:]
	return found


def check(what, right, *more):
	global failed
	failed += not right
	print(f"{'ok     ' if right else 'FAILED '} {what}", *([] if right else more))


def main():
	if not os.environ.get("DISPLAY") and not os.environ.get("WAYLAND_DISPLAY"):
		print("skipped: no display")
		return 77
	with tempfile.TemporaryDirectory(dir=".") as name:
		folder = Path(name).resolve()
		launcher_programs.write(folder)
		(folder / "Document").write_text("text\n")
		(folder / "No program,B30000").write_bytes(bytes(600))
		guest = "/Volumes/SystemRoot" + str(folder)

		def opened(*arguments, settle=0):
			result = subprocess.run([*sys.argv[1:], *arguments], stdin=subprocess.DEVNULL, capture_output=True, text=True,
				timeout=120)
			end = time.monotonic() + 20
			while not launchers(guest) and time.monotonic() < end and not result.returncode:
				time.sleep(0.2)
			time.sleep(settle)
			return result

		def close():
			for pid in launchers(guest):
				os.kill(pid, signal.SIGKILL)
			while launchers(guest):
				time.sleep(0.2)

		program = f"{guest}/{WAITS}"
		try:
			result = opened(program, settle=4)
			first = launchers(guest)
			check("open <program> runs it", not result.returncode and list(first.values()) == [[program]], result, first)
			result = opened(program, settle=4)
			check("opening it again keeps the one that runs", not result.returncode and launchers(guest) == first, result, launchers(guest))
			result = opened("-n", program, settle=4)
			check("open -n runs another one", not result.returncode and len(launchers(guest)) == 2, result, launchers(guest))
			close()
			result = opened("-a", program, f"{guest}/Document", settle=4)
			check("open -a <program> <document>", not result.returncode and list(launchers(guest).values()) == [[program, f"{guest}/Document"]],
				result, launchers(guest))
			close()
			result = opened(f"{guest}/No program,B30000")
			check("a file of that type that is no load file is not opened", result.returncode and not launchers(guest), result, launchers(guest))
		finally:
			close()
	print(f"{failed} failed" if failed else "all passed")
	return failed != 0


if __name__ == "__main__":
	sys.exit(main())
