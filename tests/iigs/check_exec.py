# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Lubos Dolezel

"""check_exec.py <exec_guest> <file_types.tsv> <command that runs a program in the guest...>

Starts applications of the Apple IIgs by their path (exec_guest.c). Each row of the table is a file with a program in it, and execve and LaunchServices
have to agree with the table on which ones are applications. The files are in a folder below the current one, which the guest sees under
/Volumes/SystemRoot. Exits with 77 without a display."""

import os
import shutil
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import launcher_programs

ENOEXEC = 8
S16 = 0xb3
failed = 0


def check(what, got, wanted):
	global failed
	failed += got != wanted
	print(f"{'ok     ' if got == wanted else 'FAILED '} {what}", *([] if got == wanted else [f"{got!r} instead of {wanted!r}"]))


def companion(path, entry):
	"""An AppleDouble file with the ProDOS entry only"""
	header = struct.pack(">II16xH", 0x00051607, 0x00020000, 1) + struct.pack(">III", 11, 38, 8)
	path.with_name("._" + path.name).write_bytes(header + entry)


def rows(table):
	for line in Path(table).read_text().splitlines():
		if line and not line.startswith(("#", "name\t")):
			name, prodos, finder, kind, _aux, _source = line.split("\t")
			yield name, *(None if field == "-" else bytes.fromhex(field) for field in (prodos, finder)), int(kind, 16)


def main():
	exec_guest, table, *runner = sys.argv[1:]
	if not os.environ.get("DISPLAY") and not os.environ.get("WAYLAND_DISPLAY"):
		print("skipped: no display")
		return 77
	with tempfile.TemporaryDirectory(dir=".") as name:
		folder = Path(name).resolve()
		launcher_programs.write(folder / "programs")
		program = folder / "programs" / "Quits,B30000"

		def guest(*arguments, **more):
			result = subprocess.run([*runner, *arguments], stdin=subprocess.DEVNULL, capture_output=True, text=True, timeout=60, **more)
			return result.stdout.splitlines() or [f"exit {result.returncode}: {result.stderr.strip()}"]

		def inside(path):
			return "/Volumes/SystemRoot" + str(path)

		files = []
		for number, (file_name, prodos, finder, kind) in enumerate(rows(table)):
			path = folder / str(number) / file_name
			path.parent.mkdir()
			shutil.copyfile(program, path)
			path.chmod(0o755)  # without it execve of other files fails with EACCES
			if prodos:
				companion(path, prodos)
			if finder:
				os.setxattr(path, "user.com.apple.FinderInfo", finder.ljust(32, b"\0"))
			files.append((path, kind == S16, f"{file_name}, ProDOS {prodos and prodos.hex()}, Finder {finder and finder.hex()}"))
		found = guest(exec_guest, "file", *(inside(path) for path, _, _ in files))
		check("the rows for LaunchServices", found, [f"application {int(application)}" for _, application, _ in files])
		for path, application, what in files:
			check(what, guest(exec_guest, "execve", inside(path)), ["status 0" if application else f"errno {ENOEXEC}"])

		check("without the permission to execute", guest(exec_guest, "execve", inside(program)), ["status 0"])
		check("posix_spawn", guest(exec_guest, "spawn", inside(program)), ["status 0"])
		link = folder / "Link"
		link.symlink_to("programs/Quits,B30000")
		check("a symbolic link", guest(exec_guest, "execve", inside(link)), ["status 0"])
		(folder / "Document").write_text("text\n")
		reads = inside(folder / "programs" / "Wants a document,B30000")
		check("an argument is a document", guest(exec_guest, "execve", reads, inside(folder / "Document")), ["status 0"])
		dash = folder / "--print"
		dash.write_text("text\n")
		check("an argument is no option of the launcher", guest(exec_guest, "execve", reads, inside(dash)), ["status 0"])

		broken = folder / "Broken,B30000"
		broken.write_bytes(program.read_bytes()[:40])
		broken.chmod(0o755)
		check("no load file", guest(exec_guest, "execve", inside(broken)), [f"errno {ENOEXEC}"])
		script = folder / "Script,B30000"
		script.write_text("echo a script\n")
		script.chmod(0o755)
		check("a script of that type", guest(exec_guest, "execve", inside(script)), ["a script", "status 0"])

		shell = ["/bin/sh", "-c", 'cd "$1" && "./$2"; echo "status $?"', "sh", inside(program.parent), program.name]
		program.chmod(0o755)
		check("a shell, ./PROGRAM", guest(exec_guest, "execve", *shell), ["status 0", "status 0"])
	print(f"{failed} failed" if failed else "all passed")
	return failed != 0


if __name__ == "__main__":
	sys.exit(main())
