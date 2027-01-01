# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Lubos Dolezel

"""check_documents.py <LaunchIIgsApp> <command that runs the guest's bash...>

The documents that a program gets when it starts, for opening and for printing, and text that goes from Darling's clipboard to a program and
back. The programs are in a folder below the current one, which the guest sees under /Volumes/SystemRoot. The test replaces what is on the
clipboard. Exits with 77 without a display."""

import os
import shlex
import signal
import subprocess
import sys
import tempfile
import time
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import check_launcher
import launcher_programs

failed = 0


def main():
	global failed
	if not os.environ.get("DISPLAY") and not os.environ.get("WAYLAND_DISPLAY"):
		print("skipped: no display")
		return 77
	launcher, *shell = sys.argv[1:]
	with tempfile.TemporaryDirectory(dir=".") as name:
		folder = Path(name).resolve()
		for part in ("disk", "elsewhere"):
			(folder / part).mkdir()
		launcher_programs.write(folder / "disk")
		(folder / "disk/Letter").write_text("a letter on the disk")
		(folder / "elsewhere/Note").write_text("a note in another folder")
		guest = "/Volumes/SystemRoot" + str(folder)

		def check(what, expected, program, *documents, options=(), before="nothing"):
			"""The text on the clipboard after the program has run"""
			global failed
			run = shlex.join(["/Volumes/SystemRoot" + launcher, *options,
				f"{guest}/disk/{program},B30000", *(f"{guest}/{document}" for document in documents)])
			script = f"PATH=/usr/bin:/bin; printf %s {shlex.quote(before)} | pbcopy && {run} >&2 && pbpaste"
			with tempfile.TemporaryFile("w+") as output, tempfile.TemporaryFile("w+") as messages:
				process = subprocess.Popen([*shell, "-c", script], stdin=subprocess.DEVNULL, stdout=output, stderr=messages)
				while process.poll() is None:
					for pid in check_launcher.alerts(program): # the program has failed, and the launcher waits for an answer
						os.kill(pid, signal.SIGTERM)
					time.sleep(0.1)
				output.seek(0)
				messages.seek(0)
				text = output.read()
				right = not process.returncode and text == expected
				failed += not right
				print(f"{'ok     ' if right else 'FAILED '} {what}", *([] if right else [process.returncode, repr(text), messages.read()]))

		check("a document on the program's disk is opened", "0a letter on the disk", "Copies its document", "disk/Letter")
		check("a document in another folder is opened", "0a note in another folder", "Copies its document", "elsewhere/Note")
		check("--print asks the program to print it", "1a letter on the disk", "Copies its document", "disk/Letter", options=["--print"])
		check("text goes from Darling to the program and back", "pasted: some text", "Copies what it pastes", before="some text")
	print(f"{failed} failed" if failed else "all passed")
	return failed != 0


if __name__ == "__main__":
	sys.exit(main())
