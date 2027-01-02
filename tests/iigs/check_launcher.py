# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Lubos Dolezel

"""check_launcher.py [--only NAME] <command that runs the launcher...>

Runs small programs in LaunchIIgsApp and checks how each one ends: its status, what the launcher writes, and whether the user gets an alert.
An alert stays until it is answered, so the test ends its process, as closing it would. The programs are in a folder below the current one,
which the guest sees under /Volumes/SystemRoot. Exits with 77 without a display."""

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

# The status, what the launcher must say (None = nothing at all), and the program that the alert names if it is another one
ENDS = {
	"Quits": (0, None),
	"Works and quits": (0, None),
	"Is refused and quits": (1, "GS/OS call $2077"),
	"Is refused and says so": (0, "GS/OS call $2077"),
	"Tries the disk": (0, None),
	"Tries the disk and works": (0, None),
	"Reads the disk": (1, "disk"),
	"Reads the disk and looks for events": (0, None),
	"Waits for each tick": (0, None),
	"Waits for a line of the screen": (0, None),
	"Looks for the boot file": (0, None),
	"Breaks": (1, "software break"),
	"Asks for a disk": (None, None),
	"Starts another": (1, "software break", "Breaks"),
}
LONGEST = 90
WAITS = 20 # a program whose status is None still shows its dialog after this time


def alerts(program):
	"""The processes that show an alert about the program"""
	found = []
	for entry in Path("/proc").iterdir():
		if entry.name.isdigit():
			try:
				line = (entry / "cmdline").read_bytes().split(b"\0")
			except OSError:
				continue
			if b"-explain-end" in line and any(program.encode() in part for part in line):
				found.append(int(entry.name))
	return found


def run(command, folder, program, named, longest):
	"""The status (None if it did not end), the output, and whether there was an alert"""
	path = "/Volumes/SystemRoot" + str(folder / f"{program},B30000")
	with tempfile.TemporaryFile("w+") as output:
		process = subprocess.Popen([*command, path], stdin=subprocess.DEVNULL, stdout=output, stderr=output)
		alert, end = False, time.monotonic() + longest
		while process.poll() is None and time.monotonic() < end:
			for pid in alerts(named):
				if not alert:
					time.sleep(1) # it must stay
				alert = True
				try:
					os.kill(pid, signal.SIGTERM)
				except ProcessLookupError:
					pass
			time.sleep(0.1)
		late = process.poll() is None
		if late:
			process.kill()
		process.wait()
		output.seek(0)
		return None if late else process.returncode, output.read(), alert


def main():
	command, only = sys.argv[1:], None
	if command[:1] == ["--only"]:
		only, command = command[1], command[2:]
	if not os.environ.get("DISPLAY") and not os.environ.get("WAYLAND_DISPLAY"):
		print("skipped: no display")
		return 77
	failed = 0
	with tempfile.TemporaryDirectory(dir=".") as name:
		folder = Path(name).resolve()
		launcher_programs.write(folder)
		for program, (status, says, *other) in ENDS.items():
			if only not in (None, program):
				continue
			got, output, alert = run(command, folder, program, *other or [program], WAITS if status is None else LONGEST)
			lines = [line for line in output.splitlines() if line.startswith("LaunchIIgsApp: ")]
			right = got == status and alert == (status not in (0, None)) and (not lines if says is None else says in output)
			failed += not right
			print(f"{'ok     ' if right else 'FAILED '} {program}: {'still running' if got is None else f'status {got}'}, {'an alert' if alert else 'no alert'}")
			if not right:
				print(output)
	print(f"{failed} failed" if failed else "all passed")
	return failed != 0


if __name__ == "__main__":
	sys.exit(main())
