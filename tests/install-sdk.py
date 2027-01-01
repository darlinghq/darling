#!/usr/bin/env python3
"""Exercise tools/install-sdk.py and the CMake install(CODE) flow without a Darling build."""
import os
from pathlib import Path
import stat
import subprocess
import sys
import tempfile
import unittest

REPO = Path(__file__).resolve().parents[1]
SCRIPT = REPO / 'tools/install-sdk.py'
SYMLINK_MODULE = REPO / 'cmake/InstallSymlink.cmake'


class InstallSDKTest(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory(prefix='darling-sdk-')
        self.addCleanup(self.tmp.cleanup)
        self.root = Path(self.tmp.name)
        self.ext = self.root / 'external'
        self.src = self.root / 'src_sdk'
        self.overlay = self.root / 'build_sdk'
        self.dst = self.root / 'dst_sdk'
        self.ext.mkdir()
        self.src.mkdir()
        self.overlay.mkdir()

        # Internal framework layout with relative symlinks
        ver_a = self.src / 'System/Library/Frameworks/Foo.framework/Versions/A/Headers'
        ver_a.mkdir(parents=True)
        (ver_a / 'Foo.h').write_text('// in-tree\n')
        os.symlink('A', self.src / 'System/Library/Frameworks/Foo.framework/Versions/Current')
        os.symlink('Versions/Current/Headers', self.src / 'System/Library/Frameworks/Foo.framework/Headers')

        # External file and directory symlinks
        (self.ext / 'ext.h').write_text('// external file\n')
        ext_dir = self.ext / 'ext_dir'
        ext_dir.mkdir()
        (ext_dir / 'sub.h').write_text('// external dir file\n')
        (ext_dir / 'tool').write_text('#!/bin/sh\n')
        os.chmod(ext_dir / 'tool', 0o755)

        inc = self.src / 'usr/include'
        inc.mkdir(parents=True)
        os.symlink(os.path.relpath(self.ext / 'ext.h', inc), inc / 'ext.h')
        os.symlink(os.path.relpath(ext_dir, inc), inc / 'ext_dir')
        os.symlink('../../../missing_submodule/missing.h', inc / 'missing.h')

        # Excluded usr/lib with stale dylib and broken build symlink
        usr_lib = self.src / 'usr/lib'
        usr_lib.mkdir(parents=True)
        (usr_lib / 'stale.dylib').write_text('stale')
        os.symlink('../../../build/src/libSystem.dylib', usr_lib / 'libSystem.dylib')

        # Build overlay overrides an existing header and adds a generated one
        ov_inc = self.overlay / 'usr/include'
        ov_inc.mkdir(parents=True)
        (ov_inc / 'ext.h').write_text('// generated overlay\n')
        (ov_inc / 'gen.h').write_text('// brand new\n')

    def run_script(self, *args, umask_val=None):
        def preexec():
            if umask_val is not None:
                os.umask(umask_val)
        return subprocess.run(
            [sys.executable, str(SCRIPT), *args],
            text=True,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            preexec_fn=preexec if umask_val is not None else None,
        )

    def test_preserves_internal_symlinks_and_dereferences_external(self):
        res = self.run_script(
            str(self.dst), str(self.src),
            '--exclude-prefix', 'usr/lib',
            '--overlay', str(self.overlay),
            umask_val=0o077,
        )
        self.assertEqual(res.returncode, 0, res.stderr)
        self.assertIn('skipped 1 dangling external symlink', res.stderr)

        fw = self.dst / 'System/Library/Frameworks/Foo.framework'
        self.assertTrue((fw / 'Versions/Current').is_symlink())
        self.assertEqual(os.readlink(fw / 'Versions/Current'), 'A')
        self.assertTrue((fw / 'Headers').is_symlink())
        self.assertEqual(os.readlink(fw / 'Headers'), 'Versions/Current/Headers')

        ext_h = self.dst / 'usr/include/ext.h'
        self.assertFalse(ext_h.is_symlink())
        self.assertEqual(ext_h.read_text(), '// generated overlay\n')
        self.assertEqual((self.dst / 'usr/include/gen.h').read_text(), '// brand new\n')

        sub_h = self.dst / 'usr/include/ext_dir/sub.h'
        tool = self.dst / 'usr/include/ext_dir/tool'
        self.assertFalse((self.dst / 'usr/include/ext_dir').is_symlink())
        self.assertEqual(sub_h.read_text(), '// external dir file\n')
        self.assertEqual(stat.S_IMODE(sub_h.stat().st_mode), 0o644)
        self.assertEqual(stat.S_IMODE(tool.stat().st_mode), 0o755)
        self.assertEqual(stat.S_IMODE((self.dst / 'usr/include').stat().st_mode), 0o755)

        self.assertFalse((self.dst / 'usr/lib').exists())
        self.assertFalse(os.path.lexists(self.dst / 'usr/include/missing.h'))

    def test_reinstall_replaces_existing_symlink_without_write_through(self):
        victim = self.root / 'victim.h'
        victim.write_text('keep intact\n')
        (self.dst / 'usr/include').mkdir(parents=True)
        os.symlink(str(victim), self.dst / 'usr/include/ext.h')

        res = self.run_script(
            str(self.dst), str(self.src),
            '--exclude-prefix', 'usr/lib',
            '--overlay', str(self.overlay),
        )
        self.assertEqual(res.returncode, 0, res.stderr)
        self.assertFalse((self.dst / 'usr/include/ext.h').is_symlink())
        self.assertEqual((self.dst / 'usr/include/ext.h').read_text(), '// generated overlay\n')
        self.assertEqual(victim.read_text(), 'keep intact\n')

    def test_missing_source_fails_fatally(self):
        res = self.run_script(str(self.dst), str(self.root / 'does_not_exist'))
        self.assertNotEqual(res.returncode, 0)

    def test_file_colliding_with_directory_fails_fatally(self):
        (self.dst / 'usr/include/ext.h').mkdir(parents=True)
        res = self.run_script(str(self.dst), str(self.src), '--exclude-prefix', 'usr/lib')
        self.assertNotEqual(res.returncode, 0)

    def test_cmake_install_with_spaces_in_destdir(self):
        stage = self.root / 'stage with spaces'
        prefix = self.root / 'prefix with spaces'
        proj = self.root / 'cmake_proj'
        build = self.root / 'cmake_build'
        proj.mkdir()
        sdks = f"{prefix}/libexec/darling/Library/Developer/CommandLineTools/SDKs"
        (proj / 'CMakeLists.txt').write_text(f'''cmake_minimum_required(VERSION 3.13)
project(sdk_fixture NONE)
include("{SYMLINK_MODULE}")
set(_sdk_code [=[
    set(_sdk_dst "$ENV{{DESTDIR}}{sdks}/MacOSX.sdk")
    execute_process(
        COMMAND "{sys.executable}" "{SCRIPT}"
            "${{_sdk_dst}}" "{self.src}"
            --exclude-prefix usr/lib
            --overlay "{self.overlay}"
        RESULT_VARIABLE _sdk_rc)
    if(NOT _sdk_rc STREQUAL "0")
        message(FATAL_ERROR "sdk install failed: ${{_sdk_rc}}")
    endif()
]=])
string(CONFIGURE "${{_sdk_code}}" _sdk_code @ONLY)
install(CODE "${{_sdk_code}}")
InstallSymlink("MacOSX.sdk" "{sdks}/MacOSX10.13.sdk")
''')
        cfg = subprocess.run(
            ['cmake', '-S', str(proj), '-B', str(build), f'-DCMAKE_INSTALL_PREFIX={prefix}'],
            text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
        )
        self.assertEqual(cfg.returncode, 0, cfg.stdout)
        env = dict(os.environ, DESTDIR=str(stage))
        inst = subprocess.run(
            ['cmake', '-P', str(build / 'cmake_install.cmake')],
            env=env, text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
        )
        self.assertEqual(inst.returncode, 0, inst.stdout)
        dest_sdks = stage / sdks.lstrip('/')
        self.assertEqual(os.readlink(dest_sdks / 'MacOSX10.13.sdk'), 'MacOSX.sdk')
        self.assertEqual((dest_sdks / 'MacOSX.sdk/usr/include/ext.h').read_text(), '// generated overlay\n')
        self.assertFalse((dest_sdks / 'MacOSX.sdk/usr/lib').exists())


if __name__ == '__main__':
    unittest.main()
