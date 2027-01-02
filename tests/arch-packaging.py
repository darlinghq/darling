#!/usr/bin/env python3
"""Build the Arch package (arch/PKGBUILD) from a small fixture of install trees and check it."""
import hashlib
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
CCTOOLS = Path(os.environ.get('CCTOOLS_INCLUDE') or ROOT / 'src/external/cctools-port/cctools/include')


def components():
    body = re.search(r'^_components=\((.*?)\)', (ROOT / 'arch/PKGBUILD').read_text(), re.S | re.M).group(1)
    return body.split()


def run(*command, **kwargs):
    return subprocess.run(command, check=True, text=True, stdout=subprocess.PIPE, **kwargs).stdout


class Text(unittest.TestCase):
    def test_components_match_debian(self):
        rules = (ROOT / 'debian/rules').read_text()
        body = re.search(r'^DARLING_COMPONENTS = \\\n((?:\t.*\n)+)', rules, re.M).group(1)
        debian = body.replace('\\', ' ').split()
        self.assertEqual(components(), [c for c in debian if c != 'cli_dev'] + ['core_native'])


class Package(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.tmp = Path(tmp.name)
        self.trees = self.tmp / 'trees'
        for component in components() + ['cli_dev']:
            self.write(component, 'usr/libexec/darling/usr/share/stub/' + component, component)
        # makepkg drops these by default (a static library when its shared one is beside it)
        for name in ('perl.pod', '.packlist', 'libguest.a', 'libguest.so', 'libguest.la'):
            self.write('perl', 'usr/libexec/darling/usr/lib/' + name, name)
        # and compresses this one
        self.write('system', 'usr/share/man/man1/fixture.1', 'manual')
        (self.trees / 'core/usr/libexec/darling/Library/Preferences').mkdir(parents=True)
        self.iridium('libLLVM-21.so')

        # The launcher and a server that needs a library by soname, with their symbol tables
        native = self.trees / 'core_native/usr/bin'
        native.mkdir(parents=True)
        (self.tmp / 'lib.c').write_text('int fixture(void) { return 0; }\n')
        (self.tmp / 'main.c').write_text('int fixture(void);\nint main(void) { return fixture(); }\n')
        run('cc', '-shared', '-fPIC', '-Wl,-soname,libcrypto.so.4', str(self.tmp / 'lib.c'),
            '-o', str(self.tmp / 'libfixture.so'))
        for name in ('darling', 'darlingserver'):
            run('cc', str(self.tmp / 'main.c'), str(self.tmp / 'libfixture.so'), '-o', str(native / name))
        (native / 'darling').chmod(0o755)
        for path in ('usr/libexec/darling/bin/mldr', 'usr/libexec/darling/usr/libexec/darling/mldr'):
            target = self.trees / 'core_native' / path
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy(native / 'darlingserver', target)

        self.wrapper('gui', 'libX11.so.6')
        self.wrapper('gui', 'libjpeg.so.8')
        self.wrapper('gui', 'libavcodec.so.63', optional=True)
        self.wrapper('gui', 'libOpenCL.so.1', optional=True)
        # elfdep's report of the library libiridium names, under its other spelling
        self.wrapper('gui', 'libLLVM.so.21.1', optional=True)
        # Darling's own library, shipped in the same package
        self.wrapper('core', 'libdarling-own.so')
        self.write('core', 'usr/libexec/darling/usr/lib/native/libdarling-own.so', 'own')

    def write(self, component, path, text):
        target = self.trees / component / path
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_text(text)

    def iridium(self, name):
        self.write('cli_dev_gui_common', 'usr/libexec/darling/usr/lib/darling/libiridium.dylib',
                   'code\0libLLVM-\0%s\0' % name)

    def depends(self):
        result, packages = self.makepkg()
        self.assertEqual(result.returncode, 0, result.stdout)
        info = run('bsdtar', '-xOf', str(packages[0]), '.PKGINFO')
        return re.findall(r'^depend = (.*)$', info, re.M)

    def wrapper(self, component, soname, optional=False):
        """A Mach-O file that names a host library as wrapgen's wrappers do."""
        target = self.trees / component / ('usr/libexec/darling/usr/lib/native/%s.dylib' % soname)
        target.parent.mkdir(parents=True, exist_ok=True)
        source = self.tmp / 'wrapper.c'
        source.write_text('__attribute__((used, section("__TEXT,__%s"))) static const char name[] = "%s";\n'
                          % ('elfoptional' if optional else 'elfname', soname))
        run('clang', '-target', 'arm64-apple-macos11', '-c', str(source), '-o', str(target))

    def makepkg(self):
        out = self.tmp / 'out'
        env = dict(os.environ, HOME=str(self.tmp), XDG_CONFIG_HOME=str(self.tmp), BUILDDIR=str(self.tmp / 'build'),
                   PKGDEST=str(out), SRCDEST=str(out), LOGDEST=str(out), CCTOOLS_INCLUDE=str(CCTOOLS),
                   DARLING_PREBUILT_TREES=str(self.trees), DARLING_COMMIT_DATE='20260101', LC_ALL='C')
        for name in ('PKGEXT', 'MAKEPKG_CONF'):
            env.pop(name, None)
        result = subprocess.run(['makepkg', '--nodeps', '--force'], cwd=ROOT / 'arch', env=env, text=True,
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        return result, list(out.glob('darling-*.pkg.tar.zst'))

    def assert_fails(self, message):
        result, packages = self.makepkg()
        self.assertNotEqual(result.returncode, 0, result.stdout)
        self.assertIn(message, result.stdout)
        self.assertEqual(packages, [])

    def test_package(self):
        result, packages = self.makepkg()
        self.assertEqual(result.returncode, 0, result.stdout)
        package, = packages
        self.assertTrue(package.name.startswith('darling-0.1.20260101-1-'), package.name)

        info = {}
        for line in run('bsdtar', '-xOf', str(package), '.PKGINFO').splitlines():
            key, separator, value = line.partition(' = ')
            if separator:
                info.setdefault(key, []).append(value)
        self.assertEqual(sorted(info['depend']), sorted(
            ['python', 'xdg-user-dirs', 'glibc', 'libcrypto.so=4-64', 'libx11', 'libjpeg.so=8-64',
             'libavcodec.so=63-64', 'llvm21-libs', 'libvulkan.so=1-64', 'vulkan-driver', 'mesa']))
        self.assertEqual(info['optdepend'], ['ocl-icd: OpenCL programs', 'pulse-native-provider: sound',
            'libxtst: Mac programs sending mouse and keyboard input to other programs on X11',
            'fprintd: fingerprint prompts of Mac programs', 'polkit: password prompts of Mac programs'])
        self.assertIn('darling-bin', info['conflict'])
        self.assertIn('darling-core', info['conflict'])

        modes = {}
        for line in run('bsdtar', '--numeric-owner', '-tvf', str(package)).splitlines():
            fields = line.split(None, 8)
            self.assertEqual(fields[2:4], ['0', '0'], line)
            modes[fields[8]] = fields[0]
        self.assertEqual(modes['usr/bin/darling'], '-rwsr-xr-x')
        self.assertEqual(modes['usr/lib/darling/shutdown-user.sh'], '-rwxr-xr-x')
        self.assertIn('usr/libexec/darling/Library/Preferences/', modes)
        self.assertIn('usr/share/licenses/darling/copyright', modes)
        self.assertIn('usr/share/licenses/darling/THIRD-PARTY-NOTICES.md', modes)
        self.assertNotIn('usr/libexec/darling/usr/share/stub/cli_dev', modes)

        extracted = self.tmp / 'extracted'
        extracted.mkdir()
        run('bsdtar', '-xf', str(package), '-C', str(extracted))
        for component in components():
            for source in (self.trees / component).rglob('*'):
                if source.is_file():
                    target = extracted / source.relative_to(self.trees / component)
                    self.assertEqual(hashlib.sha256(target.read_bytes()).digest(),
                                     hashlib.sha256(source.read_bytes()).digest(), str(target))

        # pacman runs these functions of .INSTALL
        for hook in ('pre_upgrade', 'post_upgrade', 'pre_remove'):
            # a failing shutdown is a warning, not a failed hook
            calls = run('bash', '-c', 'bash() { echo "$*"; return 1; }; . ./.INSTALL; ' + hook, cwd=extracted)
            self.assertIn('warning: Darling could not be shut down', calls, hook)
            self.assertIn('/usr/lib/darling/shutdown-user.sh /usr\n', calls, hook)

    def test_unlisted_library_fails(self):
        self.wrapper('gui', 'libunlisted.so.1')
        self.assert_fails('no Arch package is listed for: libunlisted.so.1')

    def test_llvm_comes_from_the_tree(self):
        shutil.rmtree(self.trees / 'gui/usr/libexec/darling/usr/lib/native')
        self.iridium('libLLVM.so.23.1')
        depends = self.depends()
        self.assertIn('libLLVM.so=23.1-64', depends)
        self.assertNotIn('llvm21-libs', depends)

    def test_unnamed_llvm_fails(self):
        self.iridium('none')
        self.assert_fails('libiridium.dylib names no LLVM library')

    def test_unmapped_llvm_fails(self):
        self.iridium('libLLVM-99.so')
        self.assert_fails('no Arch package is listed for: libLLVM-99.so')

    def test_server_without_execute_mode_fails(self):
        (self.trees / 'core_native/usr/bin/darlingserver').chmod(0o644)
        self.assert_fails('usr/bin/darlingserver is not executable')

    def test_loader_without_execute_mode_fails(self):
        for path in ('libexec/darling/bin/mldr', 'libexec/darling/usr/libexec/darling/mldr'):
            loader = self.trees / 'core_native/usr' / path
            loader.chmod(0o644)
            self.assert_fails('usr/%s is not executable' % path)
            loader.chmod(0o755)

    def test_launcher_for_another_cpu_fails(self):
        other = 'x86_64' if os.uname().machine == 'aarch64' else 'aarch64'
        run('clang', '-target', other + '-linux-gnu', '-c', str(self.tmp / 'lib.c'),
            '-o', str(self.trees / 'core_native/usr/bin/darling'))
        self.assert_fails('usr/bin/darling is not built for')

        # for this CPU, but no ELF file names a library
        run('cc', '-c', str(self.tmp / 'lib.c'), '-o', str(self.trees / 'core_native/usr/bin/darling'))
        for program in (self.trees / 'core_native').rglob('*'):
            if program.name in ('darlingserver', 'mldr'):
                program.write_text('#!/bin/sh\n')
        self.assert_fails('the ELF files name no C library')

    def test_32_bit_library_fails(self):
        target, emulation = {'aarch64': ('armv7-linux-gnueabihf', 'armelf_linux_eabi'),
                             'x86_64': ('i386-linux-gnu', 'elf_i386')}[os.uname().machine]
        run('clang', '-target', target, '-fPIC', '-c', str(self.tmp / 'lib.c'), '-o', str(self.tmp / 'lib32.o'))
        library = self.tmp / 'lib32fixture.so'
        run('ld', '-m', emulation, '-shared', '-soname', library.name, str(self.tmp / 'lib32.o'), '-o', str(library))
        native = self.trees / 'core_native/usr/libexec/darling/lib'
        native.mkdir(parents=True)
        run('ld', '-m', emulation, '-shared', str(self.tmp / 'lib32.o'), '--no-as-needed', str(library),
            '-o', str(native / 'user32.so'))
        self.assert_fails('no Arch package is listed for: lib32fixture.so(32-bit)')

    def test_elfdep_crash_fails(self):
        # a fat header whose only slice lies far outside the file
        bad = self.trees / 'core/usr/libexec/darling/usr/lib/bad'
        bad.parent.mkdir(parents=True, exist_ok=True)
        bad.write_bytes(bytes.fromhex('cafebabe 00000001 00000000 00000000 7fff0000 00000000 00000000'))
        self.assert_fails('elfdep failed on')

    def test_file_in_two_components_fails(self):
        self.write('gui', 'usr/libexec/darling/usr/share/stub/core', 'other')
        self.assert_fails('files in more than one component')

    def test_missing_component_fails(self):
        shutil.rmtree(self.trees / 'ruby')
        self.assert_fails('no tree for component ruby')


if __name__ == '__main__':
    # The text check always runs. Building needs makepkg, which refuses to run as root; ctest
    # reports the rest as a skip (exit status 77).
    missing = [tool for tool in ('makepkg', 'fakeroot', 'bsdtar', 'zstd', 'cc', 'clang', 'readelf')
               if not shutil.which(tool)]
    if not (CCTOOLS / 'mach-o/loader.h').exists():
        missing.append('the cctools-port headers')
    if os.geteuid() == 0:
        missing.append('a user other than root')
    suite = unittest.defaultTestLoader.loadTestsFromTestCase(Text)
    if not missing:
        suite.addTests(unittest.defaultTestLoader.loadTestsFromTestCase(Package))
    if not unittest.TextTestRunner().run(suite).wasSuccessful():
        sys.exit(1)
    if missing:
        print('SKIP: building the package needs ' + ', '.join(missing))
        sys.exit(77)
