#!/usr/bin/env python3
# Run with: python3 tests/swift-toolchain.py
# Host-only discovery tests; fake compilers do not build Swift SDK overlays.
# Swiftly's proxy and location-query contract:
# https://www.swift.org/swiftly/documentation/swiftly/use-toolchains/
# https://github.com/swiftlang/swiftly/blob/main/DESIGN.md

import hashlib
import os
from pathlib import Path
import platform
import re
import shlex
import shutil
import subprocess
import tarfile
import tempfile
import unittest


CMAKE = os.environ.get('CMAKE') or shutil.which('cmake')
MODULE = Path(__file__).resolve().parents[1] / 'cmake' / 'swift_toolchain.cmake'
DOWNLOAD_MODULE = MODULE.with_name('swift_toolchain_download.cmake')


@unittest.skipUnless(CMAKE, 'cmake is required')
class SwiftToolchainTests(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory(prefix='darling-swift-toolchain-')
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name).resolve()
        self.bin = self.root / 'manager' / 'bin'
        self.bin.mkdir(parents=True)
        self.toolchain = self.root / 'selected toolchain'
        self.compiler = self.toolchain / 'usr' / 'bin' / 'swiftc'
        self.compiler.parent.mkdir(parents=True)
        for resource in ('lib/swift/shims', 'lib/clang'):
            (self.toolchain / 'usr' / resource).mkdir(parents=True)
        self.write_compiler('6.4.2')
        self.write_proxy(str(self.toolchain))
        (self.bin / 'swiftc').symlink_to('swiftly')

    def write_compiler(self, version):
        self.compiler.write_text(
            '#!/bin/sh\n'
            '[ "$1" = --version ] || exit 1\n'
            "printf '%s\\n' " + shlex.quote('Swift version ' + version) + '\n')
        self.compiler.chmod(0o755)

    def write_proxy(self, location, status=0):
        proxy = self.bin / 'swiftly'
        proxy.write_text(
            '#!/bin/sh\n'
            'if [ "$1" = use ] && [ "$2" = --print-location ] && [ "$#" = 2 ]; then\n'
            "  printf '%s\\n' " + shlex.quote(location) + '\n'
            '  exit ' + str(status) + '\n'
            'fi\n'
            '[ "$1" = --version ] || exit 1\n'
            "printf '%s\\n' 'Swift version 6.4.2'\n")
        proxy.chmod(0o755)

    def detect(self, override=None, search_path=None, options=(), returncode=0):
        result = self.root / 'result.txt'
        script = self.root / 'probe.cmake'
        script.write_text(
            'include([=[' + str(MODULE) + ']=])\n'
            'file(WRITE [=[' + str(result) + ']=] '
            '"${SWIFT_TOOLCHAIN_FOUND}\n${SWIFT_COMPILER}\n'
            '${SWIFT_TOOLCHAIN_USR}\n${SWIFT_TOOLCHAIN_VERSION}\n")\n')
        command = [CMAKE, '-DCMAKE_PROGRAM_PATH=' + str(search_path or self.bin),
                   '-DSWIFT_TOOLCHAIN_DOWNLOAD=OFF']
        if override is not None:
            command.append('-DSWIFT_TOOLCHAIN=' + str(override))
        command += ['-D' + option for option in options]
        command += ['-P', str(script)]
        env = dict(os.environ)
        env.pop('SWIFT_TOOLCHAIN', None)
        env['PATH'] = str(self.bin) + os.pathsep + env.get('PATH', '')
        run = subprocess.run(command, cwd=self.root, env=env, text=True,
                             stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        self.output = ' '.join(run.stdout.split())
        if returncode:
            self.assertNotEqual(run.returncode, 0, run.stdout)
            return None
        self.assertEqual(run.returncode, 0, run.stdout)
        values = result.read_text().splitlines()
        self.assertEqual(len(values), 4, run.stdout)
        return values

    def expect_selected(self, values, version='6.4.2'):
        self.assertEqual(values, ['TRUE', str(self.compiler),
                                  str(self.toolchain / 'usr'), version])

    def test_swiftly_proxy_resolves_compiler_and_resources(self):
        # The manager and selected installation are separate, nondefault paths.
        # The installation path also contains a space.
        self.expect_selected(self.detect())

    def test_swiftly_selection_is_resolved_on_reconfigure(self):
        source = self.root / 'source'
        source.mkdir()
        build = self.root / 'build'
        result = self.root / 'result.txt'
        (source / 'CMakeLists.txt').write_text(
            'cmake_minimum_required(VERSION 3.13)\n'
            'project(swift_toolchain_fixture NONE)\n'
            'include([=[' + str(MODULE) + ']=])\n'
            'get_property(discovered CACHE SWIFT_COMPILER PROPERTY VALUE)\n'
            'file(WRITE [=[' + str(result) + ']=] '
            '"${SWIFT_TOOLCHAIN_FOUND}\n${SWIFT_COMPILER}\n'
            '${SWIFT_TOOLCHAIN_USR}\n${SWIFT_TOOLCHAIN_VERSION}\n${discovered}\n")\n')
        replacement = self.root / 'replacement toolchain'
        shutil.copytree(self.toolchain, replacement)
        env = dict(os.environ)
        env.pop('SWIFT_TOOLCHAIN', None)
        for toolchain, version in ((self.toolchain, '6.4.2'), (replacement, '6.4.3')):
            with self.subTest(version=version):
                self.toolchain = toolchain
                self.compiler = toolchain / 'usr' / 'bin' / 'swiftc'
                self.write_compiler(version)
                self.write_proxy(str(toolchain))
                run = subprocess.run(
                    [CMAKE, '-S', str(source), '-B', str(build),
                     '-DCMAKE_PROGRAM_PATH=' + str(self.bin)],
                    cwd=self.root, env=env, text=True,
                    stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
                self.assertEqual(run.returncode, 0, run.stdout)
                values = result.read_text().splitlines()
                self.expect_selected(values[:4], version)
                self.assertEqual(values[4:], [str(self.bin / 'swiftc')])

    def test_direct_compiler_search_is_preserved(self):
        self.write_proxy('', status=1)
        self.expect_selected(self.detect(search_path=self.compiler.parent))

    def test_explicit_toolchain_overrides_swiftly(self):
        self.write_proxy('', status=1)
        for override in (self.toolchain, self.toolchain / 'usr'):
            with self.subTest(override=override):
                self.expect_selected(self.detect(override=override))

    def test_disabled_overlays(self):
        self.assertEqual(self.detect(override='OFF'), ['FALSE', '', '', ''])

    def test_unavailable_swiftly_selection(self):
        for location, status in (('', 0), (str(self.toolchain), 1)):
            with self.subTest(location=location, status=status):
                self.write_proxy(location, status)
                self.assertEqual(self.detect()[0], 'FALSE')

    def test_selected_compiler_version_is_checked(self):
        self.write_compiler('6.2.3')
        self.assertEqual(self.detect()[0], 'FALSE')

    def test_missing_resources_are_rejected(self):
        for resource in ('lib/swift/shims', 'lib/clang'):
            with self.subTest(resource=resource):
                path = self.toolchain / 'usr' / resource
                path.rmdir()
                self.assertEqual(self.detect()[0], 'FALSE')
                path.mkdir()

    def test_missing_selected_compiler_is_rejected(self):
        self.compiler.unlink()
        self.assertEqual(self.detect()[0], 'FALSE')

    def expect_skip_warning(self):
        # What a user who ends up without Combine.framework has to learn from the configure output
        self.assertIn('CMake Warning', self.output)
        for text in ('Combine.framework', 'Library not loaded', '-DSWIFT_TOOLCHAIN=<unpacked directory>',
                     '-DSWIFT_TOOLCHAIN_DOWNLOAD=ON', 'swift-6.3.3-RELEASE-debian12.tar.gz',
                     'src/external/swift-foundation', 'src/external/swift-cmark', '-DSWIFT_TOOLCHAIN=OFF',
                     '-DSWIFT_TOOLCHAIN_REQUIRED=ON'):
            self.assertIn(text, self.output)

    def test_skipped_overlays_warn_about_combine(self):
        absent = self.root / 'absent'
        self.assertEqual(self.detect(override=absent)[0], 'FALSE')
        self.expect_skip_warning()
        self.assertIn('no swiftc under SWIFT_TOOLCHAIN=' + str(absent), self.output)
        self.write_compiler('6.2.3')
        self.assertEqual(self.detect(override=self.toolchain)[0], 'FALSE')
        self.expect_skip_warning()
        self.assertIn('6.3 or newer is required', self.output)

    def test_found_toolchain_does_not_warn(self):
        self.expect_selected(self.detect(override=self.toolchain))
        self.assertNotIn('Warning', self.output)
        self.assertNotIn('Combine', self.output)
        self.assertIn('the Swift SDK overlays will be built', self.output)

    def test_disabled_overlays_state_the_consequence_without_a_warning(self):
        self.assertEqual(self.detect(override='OFF'), ['FALSE', '', '', ''])
        self.assertNotIn('Warning', self.output)
        self.assertIn('Combine.framework', self.output)

    def test_required_toolchain_is_an_error_when_overlays_would_be_skipped(self):
        required = ['SWIFT_TOOLCHAIN_REQUIRED=ON']
        for override in (self.root / 'absent', 'OFF'):
            with self.subTest(override=override):
                self.detect(override=override, options=required, returncode=1)
                self.assertIn('CMake Error', self.output)
                self.assertIn('Combine.framework', self.output)
        self.expect_selected(self.detect(override=self.toolchain, options=required))


@unittest.skipUnless(CMAKE and platform.system() == 'Linux' and platform.machine() in ('x86_64', 'aarch64'),
                     'the download fetches a Linux toolchain for x86_64 or aarch64')
class SwiftToolchainDownloadTests(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory(prefix='darling-swift-download-')
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name).resolve()
        platform_dir = 'debian12' if platform.machine() == 'x86_64' else 'debian12-aarch64'
        self.name = 'swift-6.3.3-RELEASE-' + platform_dir
        # The mirror has download.swift.org's layout: <base>/swift-<version>-release/<platform>/<release>/<archive>
        release = self.root / 'mirror' / 'swift-6.3.3-release' / platform_dir / 'swift-6.3.3-RELEASE'
        release.mkdir(parents=True)
        tree = self.root / 'tree' / self.name / 'usr'
        (tree / 'bin').mkdir(parents=True)
        for resource in ('lib/swift/shims', 'lib/clang'):
            (tree / resource).mkdir(parents=True)
        compiler = tree / 'bin' / 'swiftc'
        compiler.write_text('#!/bin/sh\nprintf "Swift version 6.3.3\\n"\n')
        compiler.chmod(0o755)
        self.archive = release / (self.name + '.tar.gz')
        with tarfile.open(self.archive, 'w:gz') as tar:
            tar.add(self.root / 'tree' / self.name, arcname=self.name)
        self.sha256 = hashlib.sha256(self.archive.read_bytes()).hexdigest()
        self.mirror = 'file://' + str(self.root / 'mirror')
        self.download = self.root / 'download'

    def configure(self, base=None, sha256=None, extra=(), download_flag='-DSWIFT_TOOLCHAIN_DOWNLOAD=ON', env_path=None):
        result = self.root / 'result.txt'
        script = self.root / 'probe.cmake'
        script.write_text(
            'include([=[' + str(MODULE) + ']=])\n'
            'file(WRITE [=[' + str(result) + ']=] "${SWIFT_TOOLCHAIN_FOUND}\\n${SWIFT_COMPILER}\\n")\n')
        if result.exists():
            result.unlink()
        command = [CMAKE]
        if download_flag:
            command.append(download_flag)
        command += ['-DSWIFT_TOOLCHAIN_SEARCH_SYSTEM=OFF',
                    '-DSWIFT_TOOLCHAIN_DOWNLOAD_DIR=' + str(self.download),
                    '-DSWIFT_TOOLCHAIN_DOWNLOAD_URL_BASE=' + (base or self.mirror),
                    '-DSWIFT_TOOLCHAIN_DOWNLOAD_SHA256=' + (sha256 or self.sha256), *extra, '-P', str(script)]
        env = dict(os.environ)
        env.pop('SWIFT_TOOLCHAIN', None)
        if env_path is not None:
            env['PATH'] = str(env_path)
            command.append('-DCMAKE_PROGRAM_PATH=' + str(env_path))
        run = subprocess.run(command, cwd=self.root, env=env, text=True,
                             stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        values = result.read_text().splitlines() if result.exists() else None
        return run, values

    def test_download_defaults_to_on_when_no_local_toolchain(self):
        compiler = str(self.download / self.name / 'usr' / 'bin' / 'swiftc')
        run, values = self.configure(download_flag=None, env_path=self.root / 'empty-path')
        self.assertEqual(run.returncode, 0, run.stdout)
        self.assertEqual(values, ['TRUE', compiler])

    def test_local_toolchain_is_used_before_downloading(self):
        local_bin = self.root / 'tree' / self.name / 'usr' / 'bin'
        run, values = self.configure(download_flag=None, base='file:///nonexistent', env_path=local_bin)
        self.assertEqual(run.returncode, 0, run.stdout)
        self.assertEqual(values, ['TRUE', str(local_bin / 'swiftc')])
        self.assertFalse(self.download.exists())

    def test_old_local_compiler_falls_back_to_download(self):
        old_bin = self.root / 'old' / 'usr' / 'bin'
        old_bin.mkdir(parents=True)
        for resource in ('lib/swift/shims', 'lib/clang'):
            (self.root / 'old' / 'usr' / resource).mkdir(parents=True)
        old_compiler = old_bin / 'swiftc'
        old_compiler.write_text('#!/bin/sh\nprintf "Swift version 6.2.3\\n"\n')
        old_compiler.chmod(0o755)
        compiler = str(self.download / self.name / 'usr' / 'bin' / 'swiftc')
        run, values = self.configure(download_flag=None, env_path=old_bin)
        self.assertEqual(run.returncode, 0, run.stdout)
        self.assertEqual(values, ['TRUE', compiler])

    def test_failed_download_warns_and_skips_unless_required(self):
        run, values = self.configure(base='file:///nonexistent', env_path=self.root / 'empty-path')
        self.assertEqual(run.returncode, 0, run.stdout)
        self.assertEqual(values[0], 'FALSE')
        self.assertIn('CMake Warning', run.stdout)
        run_req, values_req = self.configure(
            base='file:///nonexistent',
            extra=['-DSWIFT_TOOLCHAIN_REQUIRED=ON'],
            env_path=self.root / 'empty-path',
        )
        self.assertNotEqual(run_req.returncode, 0, run_req.stdout)
        self.assertIn('CMake Error', run_req.stdout)
        self.assertIsNone(values_req)

    def test_downloads_once_and_reuses_the_toolchain(self):
        compiler = str(self.download / self.name / 'usr' / 'bin' / 'swiftc')
        run, values = self.configure()
        self.assertEqual(run.returncode, 0, run.stdout)
        self.assertEqual(values, ['TRUE', compiler])
        self.assertFalse(list(self.download.glob('*.tar.gz')), 'the archive is deleted after unpacking')
        self.assertFalse(list(self.download.glob('*.partial')))
        run, values = self.configure(base='file:///nonexistent')
        self.assertEqual(run.returncode, 0, run.stdout)
        self.assertEqual(values, ['TRUE', compiler])
        self.assertIn('reusing', run.stdout)

    def test_project_configure_unpacks_into_the_build_directory(self):
        source = self.root / 'source'
        source.mkdir()
        (source / 'CMakeLists.txt').write_text(
            'cmake_minimum_required(VERSION 3.13)\n'
            'project(swift_toolchain_fixture NONE)\n'
            'include([=[' + str(MODULE) + ']=])\n')
        build = self.root / 'build'
        env = dict(os.environ)
        env.pop('SWIFT_TOOLCHAIN', None)
        make = shutil.which('make')
        make_arg = ['-DCMAKE_MAKE_PROGRAM=' + make] if make else []
        run = subprocess.run(
            [CMAKE, '-S', str(source), '-B', str(build), '-DSWIFT_TOOLCHAIN_SEARCH_SYSTEM=OFF',
             *make_arg, '-DSWIFT_TOOLCHAIN_DOWNLOAD=ON',
             '-DSWIFT_TOOLCHAIN_DOWNLOAD_URL_BASE=' + self.mirror,
             '-DSWIFT_TOOLCHAIN_DOWNLOAD_SHA256=' + self.sha256],
            cwd=self.root, env={**env, 'PATH': ''}, text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        self.assertEqual(run.returncode, 0, run.stdout)
        self.assertTrue((build / 'swift-toolchain' / self.name / 'usr' / 'bin' / 'swiftc').exists())
        self.assertIn('the Swift SDK overlays will be built', run.stdout)

    def test_checksum_mismatch_is_an_error_and_unpacks_nothing(self):
        run, values = self.configure(sha256='0' * 64)
        self.assertNotEqual(run.returncode, 0, run.stdout)
        self.assertIn('expected ' + '0' * 64, ' '.join(run.stdout.split()))
        self.assertIsNone(values)
        self.assertEqual([path.name for path in self.download.glob('*')], ['.lock'])

    def test_explicit_toolchain_is_not_replaced_by_a_download(self):
        absent = self.root / 'absent'
        run, values = self.configure(extra=['-DSWIFT_TOOLCHAIN=' + str(absent)])
        self.assertEqual(run.returncode, 0, run.stdout)
        self.assertEqual(values[0], 'FALSE')
        self.assertFalse(self.download.exists())

    def test_explicit_compiler_is_not_replaced_by_a_download(self):
        compiler = self.root / 'tree' / self.name / 'usr' / 'bin' / 'swiftc'
        run, values = self.configure(extra=['-DSWIFT_COMPILER_EXECUTABLE=' + str(compiler)])
        self.assertEqual(run.returncode, 0, run.stdout)
        self.assertEqual(values, ['TRUE', str(compiler)])
        self.assertFalse(self.download.exists())

    def test_archive_without_a_compiler_is_an_error(self):
        wrong = self.root / 'wrong'
        (wrong / 'other' / 'usr' / 'bin').mkdir(parents=True)
        with tarfile.open(self.archive, 'w:gz') as tar:
            tar.add(wrong / 'other', arcname='other')
        sha256 = hashlib.sha256(self.archive.read_bytes()).hexdigest()
        run, values = self.configure(sha256=sha256)
        self.assertNotEqual(run.returncode, 0, run.stdout)
        self.assertIn('did not unpack', run.stdout)
        self.assertIsNone(values)
        self.assertFalse((self.download / self.name).exists())

    def test_lock_does_not_depend_on_a_file_scope(self):
        # CMake 4.2 (Ubuntu 26.04's) pushes a file lock scope only for CMakeLists.txt, not for a `cmake -P` script, so
        # `file(LOCK ... GUARD FILE)` there dereferences an empty scope stack and the configure dies with SIGSEGV.
        text = DOWNLOAD_MODULE.read_text()
        self.assertNotRegex(text, r'(?i)file\(LOCK[^)]*GUARD\s+(FILE|FUNCTION)')
        self.assertRegex(text, r'(?i)file\(LOCK[^)]*\bRELEASE\b')

    def test_pinned_checksums_are_sha256_digests(self):
        pinned = re.findall(r'_swift_pinned_sha256 "([^"]*)"', DOWNLOAD_MODULE.read_text())
        self.assertEqual(len(pinned), 2)
        for digest in pinned:
            self.assertRegex(digest, r'^[0-9a-f]{64}$')


if __name__ == '__main__':
    unittest.main()
