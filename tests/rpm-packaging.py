#!/usr/bin/env python3
"""Check the RPM spec packages every install component, including core_native (needs no build)."""
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tarfile
import tempfile
import unittest
from unittest import mock

ROOT = Path(__file__).resolve().parents[1]
SPEC = ROOT / 'rpm/SPECS/darling.spec'
SPECS = ROOT / 'rpm/SPECS'
# it would switch the source builds below to packaging prebuilt trees
os.environ.pop('DARLING_PREBUILT_TREES', None)


def bash_array(text, name):
    body = re.search(r'^%s=\(\n(.*?)^\)' % name, text, re.S | re.M).group(1)
    # the Mach-O entries sit between %if lines
    return [line.strip() for line in body.splitlines() if not line.startswith('%')]


class SpecText(unittest.TestCase):
    def setUp(self):
        self.text = SPEC.read_text()
        self.components = bash_array(self.text, 'DARLING_COMPONENTS')
        self.suffixes = bash_array(self.text, 'PACKAGE_SUFFIXES')

    def test_core_native_is_installed(self):
        # It holds the darling launcher, mldr, darlingserver and the binfmt.d file
        self.assertIn('core_native', self.components)

    def test_every_component_has_a_package(self):
        self.assertEqual(len(self.components), len(self.suffixes))
        for suffix in self.suffixes:
            self.assertRegex(self.text, r'(?m)^%%package %s$' % re.escape(suffix))
            self.assertRegex(self.text, r'(?m)^%%files %s -f build/files\.%s\.txt$'
                             % (re.escape(suffix), re.escape(suffix)))

    def test_install_loop_covers_the_whole_array(self):
        # a fixed index range that is shorter than the arrays leaves the last components out
        # (it once left out core_native); any loop over the array indices is fine
        for upper in re.findall(r'\{0\.\.(\d+)\}', self.text):
            self.assertEqual(int(upper) + 1, len(self.suffixes), 'index range {0..%s}' % upper)

    def test_core_depends_on_core_native(self):
        self.assertRegex(self.text, r'(?m)^Requires:\s+darling-core-native = %\{version\}-%\{release\}')

    def test_macho_part_is_one_conditional(self):
        # the Mach-O subpackages sit between "%if %{with macho}" and its "%endif", core-native does not
        self.assertRegex(self.text, r'(?s)%package core-native\n.*?\n%if %\{with macho\}\n%package core\n')
        self.assertIn('-DDARLING_BUILD_MACHO=OFF', self.text)

    def test_cli_requires_the_interpreter_of_the_clt_installer(self):
        # xcode-select and softwareupdate run clt_install.py, which darling-cli ships
        xcselect = ROOT / 'src/xcselect'
        if not ('install(PROGRAMS clt_install.py ' in (xcselect / 'CMakeLists.txt').read_text()
                and (xcselect / 'clt_install.py').read_text().startswith('#!/usr/bin/python2.7\n')):
            self.skipTest('xcselect no longer installs a Python 2 script')
        control = (ROOT / 'debian/control').read_text()
        depends = re.search(r'^Package: darling-cli\n(?:.+\n)*?Depends: (.*)$', control, re.M).group(1)
        self.assertIn('darling-python2', [d.strip() for d in depends.split(',')])
        requires = re.search(r'^%package cli\n(?:.+\n)*?Requires:(.*)$', self.text, re.M).group(1)
        self.assertIn('darling-python2', requires.split())

    def test_repo_file_has_the_noarch_directory(self):
        repo = (ROOT / 'rpm/darling.repo').read_text()
        self.assertRegex(repo, r'(?m)^baseurl=.*/RPMS/\$basearch$')
        self.assertRegex(repo, r'(?m)^baseurl=.*/RPMS/noarch$')

    # The RPM packages are meant to be built the way the Debian ones are (debian/rules, debian/control): the
    # same components in the same packages, the same slices, the same CMake switches for the Mach-O part.
    @staticmethod
    def debian_list(name):
        rules = (ROOT / 'debian/rules').read_text()
        body = re.search(r'^%s = \\\n((?:\t.*\n)+)' % name, rules, re.M).group(1)
        return body.replace('\\', ' ').split()

    def test_components_and_packages_match_debian(self):
        # The first entry is core_native, which Debian builds in its own tree (debian/rules, -arch targets).
        # Debian's cli_dev component is the darling-cli-devenv package, which has a spec of its own here.
        self.assertEqual(self.components[1:], [c for c in self.debian_list('DARLING_COMPONENTS') if c != 'cli_dev'])
        self.assertEqual(self.suffixes[1:], [c for c in self.debian_list('PACKAGE_SUFFIXES') if c != 'cli-devenv'])

    def test_slices_and_cmake_switches_match_debian(self):
        rules = (ROOT / 'debian/rules').read_text()
        deb_archs = re.search(r'^DARLING_DEB_ARCHS \?= (\S+)$', rules, re.M).group(1)
        spec_archs = re.search(r'%\{!\?darling_archs:%global darling_archs (\S+)\}', self.text).group(1)
        self.assertEqual(spec_archs, deb_archs)
        # JSC_UNIFIED_BUILD used to be checked here too, but nothing reads it any more: its only
        # definition was in the pre-submodule src/external/JavaScriptCore tree. WebKit's own
        # ENABLE_UNIFIED_BUILDS replaced it, defaults to ON, and is not one of the switches the
        # per-slice external project forwards -- so requiring it would only add a dead -D to both
        # debian/rules and the spec.
        for switch in ('-DDARLING_SWIFT_WMO=ON', '-DDEBIAN_PACKAGING=ON'):
            self.assertIn(switch, rules)
            self.assertIn(switch, self.text)

    def test_debian_packages_pass_on_optional_host_libraries(self):
        stanzas = (ROOT / 'debian/control').read_text().split('\n\n')
        recommends = {s.split('\n')[0].split()[-1] for s in stanzas
                      if re.search(r'(?m)^Recommends: .*\$\{machoOptional:Depends\}', s)}
        self.assertLessEqual({'darling-iosurface', 'darling-gui', 'darling-cli-gui-common'}, recommends)

    def test_noarch_packages_are_the_debian_architecture_all_packages(self):
        control = (ROOT / 'debian/control').read_text()
        arch_all = set()
        for stanza in control.split('\n\n'):
            package = re.search(r'^Package: (\S+)$', stanza, re.M)
            if package and re.search(r'^Architecture: all$', stanza, re.M):
                arch_all.add(package.group(1))
        # the two meta packages stay per architecture in the RPM spec, darling-cli-devenv has its own
        # spec, and darling-webkit is Debian-only: the RPM spec has no WebKit package, since nothing
        # here builds the webkit component (.github/workflows/webkit.yaml does, for Debian only)
        self.assertEqual(arch_all - {'darling', 'darling-extra', 'darling-cli-devenv', 'darling-webkit'},
                         NOARCH_PACKAGES)


class SpecParsed(unittest.TestCase):
    def rpmspec(self, target, *args):
        result = subprocess.run(['rpmspec', '--target', target, *args, str(SPEC)],
                                text=True, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        self.assertEqual(result.returncode, 0, result.stderr)
        return result.stdout.split()

    def test_core_native_subpackage(self):
        for target in ('x86_64', 'aarch64'):
            self.assertIn('darling-core-native', self.rpmspec(target, '-q', '--qf', '%{name}\n'))

    def test_32_bit_libraries_only_on_x86_64(self):
        self.assertIn('glibc-devel(x86-32)', self.rpmspec('x86_64', '-q', '--buildrequires'))
        aarch64 = self.rpmspec('aarch64', '-q', '--buildrequires')
        self.assertFalse([r for r in aarch64 if '(x86-' in r], aarch64)
        self.assertIn('glibc-devel(aarch-64)', aarch64)

    def test_prebuilt_trees_need_no_build_toolchain(self):
        with mock.patch.dict(os.environ, DARLING_PREBUILT_TREES='/trees'):
            self.assertEqual(self.rpmspec('x86_64', '-q', '--buildrequires'), ['clang', 'glibc-devel(x86-64)'])
            self.assertEqual(self.rpmspec('aarch64', '-q', '--buildrequires'), [])


SONAME = 'libwrapped.so.9'
OPTIONAL_SONAME = 'liboptional.so.9'

NOARCH_PACKAGES = {
    'darling-core', 'darling-system', 'darling-cli', 'darling-ffi', 'darling-cli-gui-common',
    'darling-iokitd', 'darling-cli-devenv-gui-common', 'darling-cli-extra', 'darling-gui',
    'darling-python2', 'darling-cli-python2-common', 'darling-pyobjc', 'darling-ruby', 'darling-perl',
    'darling-jsc', 'darling-iosurface',
    'darling-cli-devenv-gui-stubs-common', 'darling-gui-stubs',
}


class DependencyGenerator(unittest.TestCase):
    """Runs the commands of darling.attr with an elfdep stand-in (needs no rpm)."""

    def generate(self, kind, classified):
        attr = (ROOT / 'tools/rpm/darling.attr').read_text()
        mode = re.search(r'(?m)^%%__darling_%s\s+%%\{_rpmconfigdir\}/darling-deps\.req (\S+) ' % kind, attr).group(1)
        with tempfile.TemporaryDirectory() as tmp:
            elfdep = Path(tmp) / 'elfdep'
            elfdep.write_text('#!/bin/sh\n[ "$1" = --classify ] && cat "$2" || cut -d " " -f 2 "$1"\n')
            elfdep.chmod(0o755)
            macho = Path(tmp) / 'wrapper.dylib'
            macho.write_text(classified + '\n')
            return subprocess.run(['sh', str(ROOT / 'tools/rpm/darling-deps.req'), mode, str(elfdep)],
                                  input=str(macho) + '\n', check=True, text=True,
                                  stdout=subprocess.PIPE).stdout.split()

    def test_required_library(self):
        self.assertEqual(self.generate('requires', 'required ' + SONAME), [SONAME + '()(64bit)'])
        self.assertEqual(self.generate('recommends', 'required ' + SONAME), [SONAME])

    def test_optional_library_is_only_recommended(self):
        self.assertEqual(self.generate('requires', 'optional ' + OPTIONAL_SONAME), [])
        self.assertEqual(self.generate('recommends', 'optional ' + OPTIONAL_SONAME),
                         [OPTIONAL_SONAME, OPTIONAL_SONAME + '()(64bit)'])


BUILD_SCRIPT = ROOT / 'rpm/build.bsh'


@unittest.skipUnless(shutil.which('rpmspec') and shutil.which('tar'), 'needs rpmspec')
class BuildScript(unittest.TestCase):
    """Runs rpm/build.bsh with rpmbuild and sudo replaced by scripts that log their arguments."""

    def run_script(self, *args, rpmspec_fails=False, trees=None):
        with tempfile.TemporaryDirectory() as tmp:
            tmp = Path(tmp)
            (tmp / 'src/rpm').mkdir(parents=True)
            shutil.copytree(SPECS, tmp / 'src/rpm/SPECS')
            shutil.copytree(ROOT / 'tools/rpm', tmp / 'src/tools/rpm')
            (tmp / 'bin').mkdir()
            log = tmp / 'log'
            for tool in ('rpmbuild', 'sudo') + (('rpmspec',) if rpmspec_fails else ()):
                script = tmp / 'bin' / tool
                script.write_text('#!/bin/sh\n%s\n' % ('exit 1' if tool == 'rpmspec' else
                                                      'echo "%s${DARLING_PREBUILT_TREES:+ trees=$DARLING_PREBUILT_TREES} $*" >> %s'
                                                      % (tool, log)))
                script.chmod(0o755)
            env = dict(os.environ, HOME=str(tmp), DARLING_SRC=str(tmp / 'src'), DARLING_COMMIT_DATE='20260101',
                       PATH=str(tmp / 'bin') + os.pathsep + os.environ['PATH'])
            if trees:
                env['DARLING_PREBUILT_TREES'] = trees
            result = subprocess.run(['bash', str(BUILD_SCRIPT), *args], env=env, text=True, cwd=tmp,
                                    stdout=subprocess.PIPE, stderr=subprocess.PIPE)
            calls = log.read_text().splitlines() if log.exists() else []
            return result, [c.split()[-1].rsplit('/', 1)[-1] for c in calls if c.startswith('rpmbuild')], calls

    def test_macho_part_is_built_on_x86_64_only(self):
        for target, built in (('x86_64', ['darling-macho-deps.spec', 'darling.spec', 'darling-cli-devenv.spec']),
                              ('aarch64', ['darling.spec'])):
            result, calls, _ = self.run_script('--target', target)
            self.assertEqual((result.returncode, calls), (0, built), result.stderr)

    def test_macho_deps_are_installed_without_a_signature_check(self):
        # the script has just built the package itself; rpm 6 rejects unsigned packages by default
        result, _, calls = self.run_script('--target', 'x86_64')
        install, = [c for c in calls if c.startswith('sudo')]
        self.assertRegex(install, r'^sudo rpm -U --force --nosignature \S+/darling-macho-deps\*\.rpm$')

    def test_rpmbuild_only_options_do_not_turn_the_macho_part_off(self):
        # rpmspec rejects --nodeps; it used to make the script skip macho-deps and darling-cli-devenv silently
        result, built, calls = self.run_script('--nodeps', '--target', 'x86_64')
        self.assertEqual((result.returncode, len(built)), (0, 3), result.stderr)
        self.assertTrue(all('--nodeps' in c for c in calls if c.startswith('rpmbuild')), calls)

    def test_with_and_without_macho_are_honoured(self):
        self.assertEqual(len(self.run_script('--without', 'macho', '--target', 'x86_64')[1]), 1)
        self.assertEqual(len(self.run_script('--with=macho', '--target', 'aarch64')[1]), 3)

    def test_prebuilt_trees_reach_rpmbuild_as_an_absolute_path(self):
        # rpmbuild runs the spec from its own build directory; 'src' is relative to where the script starts
        result, built, calls = self.run_script('--target', 'x86_64', trees='src')
        self.assertEqual((result.returncode, len(built)), (0, 3), result.stderr)
        for call in (c for c in calls if c.startswith('rpmbuild')):
            self.assertRegex(call, r' trees=/\S*/src ')
        result, built, _ = self.run_script('--target', 'x86_64', trees='missing')
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(built, [])

    def test_unreadable_spec_is_fatal(self):
        result, built, _ = self.run_script('--target', 'x86_64', rpmspec_fails=True)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn('rpmspec could not read', result.stderr)
        self.assertEqual(built, [])


STUB_CMAKE = r"""cmake_minimum_required(VERSION 3.13)
project(stub C)
option(DARLING_BUILD_MACHO "" ON)
set(DARLING_ARCHS "" CACHE STRING "")
set(CMAKE_INSTALL_DEFAULT_COMPONENT_NAME "core_native")
add_executable(darling darling.c)
install(TARGETS darling DESTINATION bin PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ
	GROUP_EXECUTE WORLD_READ WORLD_EXECUTE SETUID)
install(PROGRAMS host-script DESTINATION bin)
install(FILES Host.pm DESTINATION share/stub)
if (DARLING_BUILD_MACHO)
	foreach (c core system cli ffi cli_gui_common iokitd cli_dev_gui_common cli_extra gui python
			cli_python_common pyobjc ruby perl jsc_webkit_common jsc iosurface cli_dev_gui_stubs_common
			gui_stubs cli_dev)
		file(WRITE ${CMAKE_BINARY_DIR}/${c}.txt "${c}\n")
		string(REPLACE ";" "+" slices "${DARLING_ARCHS}")
		install(FILES ${CMAKE_BINARY_DIR}/${c}.txt DESTINATION libexec/darling/usr/share/stub
			RENAME ${c}-${slices}.txt COMPONENT ${c})
	endforeach()
	install(FILES ${CMAKE_SOURCE_DIR}/wrapper.dylib DESTINATION libexec/darling/usr/lib/native COMPONENT gui)
	install(FILES ${CMAKE_SOURCE_DIR}/optional.dylib DESTINATION libexec/darling/usr/lib/native COMPONENT gui)
	# guest scripts name interpreters that no host package has
	foreach (c perl python cli_dev)
		install(PROGRAMS ${CMAKE_SOURCE_DIR}/${c}-script DESTINATION libexec/darling/usr/bin COMPONENT ${c})
		install(FILES ${CMAKE_SOURCE_DIR}/Guest.pm DESTINATION libexec/darling/usr/share/${c} COMPONENT ${c})
		install(PROGRAMS ${CMAKE_SOURCE_DIR}/guest.pl DESTINATION libexec/darling/usr/share/${c} COMPONENT ${c})
	endforeach()
	file(COPY ${CMAKE_SOURCE_DIR}/elfdep DESTINATION ${CMAKE_BINARY_DIR}/src/buildtools)
endif()
"""


# elfdep as the prebuilt mode compiles it: prints the last line of the file
STUB_ELFDEP_C = r"""#include <stdio.h>
int main(int argc, char **argv)
{
	char line[256] = "";
	FILE *f = fopen(argv[argc - 1], "r");
	if (!f)
		return 1;
	while (fgets(line, sizeof line, f))
		;
	fputs(line, stdout);
	return 0;
}
"""


# The generators that perl-generators 1.16 adds, with their real magic, path and flags; the stand-in generator names the generator and the file
GENERATORS = {
    'perl': ('requires', r'%__perl_magic ^.*[Pp]erl .*$', '%__perl_flags exeonly'),
    'perllib': ('requires provides', r'%__perllib_magic ^Perl[[:digit:]] module source.*',
                r'%__perllib_path \\.pm$', '%__perllib_flags magic_and_path'),
    'perltest': ('requires', r'%__perltest_magic ^.*[Pp]erl[[:digit:]]* .*$',
                 r'%__perltest_path /usr/libexec/.*\\.(pl|pm|t)$', '%__perltest_flags magic_and_path'),
}


def add_generators(directory):
    stand_in = directory / 'stub-generator'
    stand_in.write_text('#!/bin/sh\nwhile read f; do echo "stub($1-${f##*/})"; done\n')
    stand_in.chmod(0o755)
    for name, (kinds, *lines) in GENERATORS.items():
        lines += ['%%__%s_%s %s %s' % (name, kind, stand_in, name) for kind in kinds.split()]
        attr = directory / 'fileattrs' / (name + '.attr')
        attr.unlink(missing_ok=True)
        attr.write_text('\n'.join(lines) + '\n')


def add_tree(tar, directory, prefix):
    for path in sorted(directory.rglob('*')):
        tar.add(path, arcname=prefix + '/' + str(path.relative_to(directory)), recursive=False)


@unittest.skipUnless(all(shutil.which(tool) for tool in ('rpmbuild', 'rpm', 'cmake', 'cc', 'clang')),
                     'needs rpmbuild, rpm, cmake, a C compiler and clang')
class SpecBuiltWithStub(unittest.TestCase):
    """Builds the spec for both targets against a stub CMake project that installs the components."""

    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory()
        tmp = Path(cls.tmp.name)
        stub = tmp / 'stub'
        stub.mkdir()
        (stub / 'CMakeLists.txt').write_text(STUB_CMAKE)
        (stub / 'darling.c').write_text('int main(void) { return 0; }\n')
        (stub / 'LICENSE').write_text('stub\n')
        for name, interpreter in (('perl-script', '/usr/bin/perl5.18'), ('python-script', '/usr/local/bin/python'),
                                  ('cli_dev-script', '/opt/guest/bin/tool'), ('host-script', '/usr/bin/python3')):
            (stub / name).write_text('#!%s\n' % interpreter)
            (stub / name).chmod(0o755)
        for name in ('Guest.pm', 'Host.pm'):
            (stub / name).write_text('package %s;\nuse strict;\n1;\n' % name[:-3])
        (stub / 'guest.pl').write_text('#!/usr/bin/perl\nuse strict;\n')
        (stub / 'guest.pl').chmod(0o755)
        # A Mach-O header, then what elfdep --classify prints for the wrapper (the stand-in prints the last line)
        header = bytes.fromhex('cffaedfe07000001030000000600000000000000000000000000000000000000')
        for name, line in (('wrapper.dylib', 'required ' + SONAME), ('optional.dylib', 'optional ' + OPTIONAL_SONAME)):
            (stub / name).write_bytes(header + b'\n' + line.encode() + b'\n')
        (stub / 'elfdep').write_text('#!/bin/sh\ntail -n 1 "$2"\n')
        (stub / 'elfdep').chmod(0o755)
        # rpm's configuration with the two files of darling-macho-deps added
        configdir = Path(subprocess.run(['rpm', '--eval', '%{_rpmconfigdir}'], check=True, text=True,
                                        stdout=subprocess.PIPE).stdout.strip())
        cls.configdir = tmp / 'rpm'
        (cls.configdir / 'fileattrs').mkdir(parents=True)
        for entry in configdir.iterdir():
            if entry.name != 'fileattrs':
                (cls.configdir / entry.name).symlink_to(entry)
        for entry in (configdir / 'fileattrs').iterdir():
            (cls.configdir / 'fileattrs' / entry.name).symlink_to(entry)
        (cls.configdir / 'fileattrs/darling.attr').symlink_to(ROOT / 'tools/rpm/darling.attr')
        (cls.configdir / 'darling-deps.req').symlink_to(ROOT / 'tools/rpm/darling-deps.req')
        add_generators(cls.configdir)
        cls.rpms = {target: cls.build_rpms(tmp / ('top-' + target), target, stub)
                    for target in ('x86_64', 'aarch64')}

        # One tree per component, and a source tree without a CMake project: nothing left to build from
        cls.trees = tmp / 'trees'
        build = tmp / 'stub-build'
        subprocess.run(['cmake', '-S', str(stub), '-B', str(build), '-DCMAKE_INSTALL_PREFIX=/usr',
                        '-DDARLING_ARCHS=i386;x86_64;arm64'], check=True, stdout=subprocess.DEVNULL)
        subprocess.run(['cmake', '--build', str(build)], check=True, stdout=subprocess.DEVNULL)
        for component in bash_array(SPEC.read_text(), 'DARLING_COMPONENTS') + ['cli_dev']:
            subprocess.run(['cmake', '-DCOMPONENT=' + component, '-P', str(build / 'cmake_install.cmake')],
                           env=dict(os.environ, DESTDIR=str(cls.trees / component)),
                           check=True, stdout=subprocess.DEVNULL)
        cls.sources = tmp / 'sources'
        (cls.sources / 'src/buildtools').mkdir(parents=True)
        (cls.sources / 'src/buildtools/elfdep.c').write_text(STUB_ELFDEP_C)
        (cls.sources / 'LICENSE').write_text('stub\n')
        cls.prebuilt = {target: cls.build_rpms(tmp / ('prebuilt-' + target), target, cls.sources, cls.trees)
                        for target in ('x86_64', 'aarch64')}

    @classmethod
    def build_rpms(cls, top, target, sources, trees=None):
        (top / 'SOURCES').mkdir(parents=True)
        with tarfile.open(top / 'SOURCES/darling.tar.gz', 'w:gz') as tar:
            add_tree(tar, sources, 'darling')
        with tarfile.open(top / 'SOURCES/darling-macho-deps.tar.gz', 'w:gz') as tar:
            add_tree(tar, ROOT / 'tools/rpm', 'darling-macho-deps')
        specs = ['darling']
        if target == 'x86_64':
            specs = ['darling-macho-deps', 'darling', 'darling-cli-devenv']
        for spec in specs:
            result = cls.rpmbuild(top, target, spec, trees)
            assert result.returncode == 0, '%s on %s:\n%s' % (spec, target, result.stdout[-3000:])
        return sorted(top.glob('RPMS/*/*.rpm'))

    @classmethod
    def rpmbuild(cls, top, target, spec, trees=None):
        env = dict(os.environ, DARLING_COMMIT_DATE='20260101', RPM_CONFIGDIR=str(cls.configdir))
        if trees:
            env['DARLING_PREBUILT_TREES'] = str(trees)
        return subprocess.run(['rpmbuild', '-bb', '--nodeps', '--target', target, '--define', '_topdir ' + str(top),
                               str(SPECS / (spec + '.spec'))],
                              env=env, text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    def query(self, rpm, fmt):
        return subprocess.run(['rpm', '-qp', '--qf', fmt, str(rpm)], check=True, text=True,
                              stdout=subprocess.PIPE).stdout

    def package_arches(self, target):
        return {self.query(rpm, '%{name}'): rpm.parent.name for rpm in self.rpms[target]}

    def test_x86_64_build_produces_the_native_and_all_noarch_packages(self):
        arches = self.package_arches('x86_64')
        self.assertEqual({n for n, a in arches.items() if a == 'x86_64'},
                         {'darling', 'darling-extra', 'darling-core-native'})
        self.assertEqual({n for n, a in arches.items() if a == 'noarch'},
                         NOARCH_PACKAGES | {'darling-cli-devenv', 'darling-macho-deps'})

    def test_aarch64_build_produces_only_the_native_packages(self):
        self.assertEqual(self.package_arches('aarch64'), {'darling': 'aarch64', 'darling-extra': 'aarch64',
                                                          'darling-core-native': 'aarch64'})

    def files(self, target, name):
        rpm, = [r for r in self.rpms[target] if self.query(r, '%{name}') == name]
        return subprocess.run(['rpm', '-qpl', str(rpm)], check=True, text=True, stdout=subprocess.PIPE).stdout.split()

    def test_slices_and_launcher_are_in_the_right_packages(self):
        self.assertEqual([Path(f).name for f in self.files('x86_64', 'darling-core')], ['core-i386+x86_64+arm64.txt'])
        self.assertEqual(self.files('aarch64', 'darling-core-native'), ['/usr/bin/darling', '/usr/bin/host-script',
                                                                        '/usr/share/stub/Host.pm'])

    def contents(self, rpm):
        fmt = ('%{name} %{arch}\n[file %{FILEMODES:perms} %{FILEUSERNAME} %{FILENAMES}\n]'
               '[requires %{REQUIRENAME} %{REQUIREVERSION}\n][recommends %{RECOMMENDNAME}\n]')
        return sorted(self.query(rpm, fmt).splitlines())

    def test_prebuilt_trees_give_the_packages_of_a_source_build(self):
        for target in ('x86_64', 'aarch64'):
            self.assertEqual([self.contents(r) for r in self.prebuilt[target]],
                             [self.contents(r) for r in self.rpms[target]])
        native, = [r for r in self.prebuilt['aarch64'] if r.name.startswith('darling-core-native')]
        self.assertIn('file -rwsr-xr-x root /usr/bin/darling', self.contents(native))

    def build_broken_trees(self, damage):
        """Builds darling.spec from a copy of the trees that damage() has changed; it has to fail."""
        with tempfile.TemporaryDirectory() as tmp:
            trees = Path(tmp) / 'trees'
            shutil.copytree(self.trees, trees)
            damage(trees)
            top = Path(tmp) / 'top'
            (top / 'SOURCES').mkdir(parents=True)
            with tarfile.open(top / 'SOURCES/darling.tar.gz', 'w:gz') as tar:
                add_tree(tar, self.sources, 'darling')
            result = self.rpmbuild(top, 'x86_64', 'darling', trees)
            self.assertNotEqual(result.returncode, 0)
            return str(trees), result.stdout

    def test_prebuilt_trees_with_a_component_missing_are_an_error(self):
        for component in ('perl', 'cli_dev'):
            trees, output = self.build_broken_trees(lambda t: shutil.rmtree(t / component))
            self.assertIn('%s/%s/.' % (trees, component), output)

    def test_prebuilt_launcher_without_setuid_is_an_error(self):
        _, output = self.build_broken_trees(lambda t: (t / 'core_native/usr/bin/darling').chmod(0o755))
        self.assertIn('darling.spec: /usr/bin/darling in the core_native tree is not setuid', output)

    def test_every_dependency_resolves_on_both_architectures(self):
        # the aarch64 repository is its own build plus the noarch packages of the x86-64 build
        noarch = [r for r in self.rpms['x86_64'] if r.parent.name == 'noarch']
        for target in ('x86_64', 'aarch64'):
            rpms = [r for r in self.rpms[target] if r.parent.name != 'noarch'] + noarch
            provided = set()
            for rpm in rpms:
                for line in self.query(rpm, '[%{PROVIDENAME} = %{PROVIDEVERSION}\n]').splitlines():
                    provided.add(line)
                    provided.add(line.split()[0])
            for rpm in rpms:
                for line in self.query(rpm, '[%{REQUIRENAME} %{REQUIREFLAGS:depflags} %{REQUIREVERSION}\n]').splitlines():
                    if not line.startswith('darling'):
                        continue
                    name, _, version = line.partition(' ')
                    wanted = line.replace('  ', ' ').strip() if version.strip() else name
                    self.assertIn(wanted, provided, '%s: %s requires %s' % (target, rpm.name, wanted))

    def dependencies(self, rpm, kind):
        return self.query(rpm, '[%%{%sNAME}\n]' % kind).split()

    def test_only_host_scripts_require_their_interpreter(self):
        for target in ('x86_64', 'aarch64'):
            # the host script of core_native, and darling-deps.req
            host = {'darling-core-native': ['/usr/bin/python3'], 'darling-macho-deps': ['/usr/bin/sh']}
            for rpm in self.rpms[target]:
                paths = [d for d in self.dependencies(rpm, 'REQUIRE') if d.startswith('/')]
                self.assertEqual(paths, host.get(self.query(rpm, '%{name}'), []), rpm.name)

    def assert_only_host_perl_dependencies(self, kind):
        # the host module of core_native shows that the generators run
        for target in ('x86_64', 'aarch64'):
            for rpm in self.rpms[target]:
                host = ['stub(perllib-Host.pm)'] if self.query(rpm, '%{name}') == 'darling-core-native' else []
                found = [d for d in self.dependencies(rpm, kind) if d.startswith('stub(')]
                self.assertEqual(found, host, rpm.name)

    def test_guest_perl_files_give_no_requirements(self):
        self.assert_only_host_perl_dependencies('REQUIRE')

    def test_guest_perl_files_give_no_provides(self):
        self.assert_only_host_perl_dependencies('PROVIDE')

    def test_generated_dependencies_are_satisfiable_on_aarch64(self):
        # Only 32-bit packages provide a bare soname, so as a requirement it makes the package uninstallable
        # on aarch64; the 64-bit form is required and the bare one recommended
        rpm, = [r for r in self.rpms['x86_64'] if self.query(r, '%{name}') == 'darling-gui']
        self.assertIn(SONAME + '()(64bit)', self.dependencies(rpm, 'REQUIRE'))
        self.assertNotIn(SONAME, self.dependencies(rpm, 'REQUIRE'))
        self.assertIn(SONAME, self.dependencies(rpm, 'RECOMMEND'))
        self.assertIn(OPTIONAL_SONAME + '()(64bit)', self.dependencies(rpm, 'RECOMMEND'))
        self.assertNotIn(OPTIONAL_SONAME + '()(64bit)', self.dependencies(rpm, 'REQUIRE'))
        for rpm in [r for r in self.rpms['x86_64'] if r.parent.name == 'noarch']:
            for name in self.dependencies(rpm, 'REQUIRE'):
                if not name.startswith(('darling', 'rpmlib(', '/', 'xdg-user-dirs')):
                    self.assertTrue(name.endswith('()(64bit)'), '%s requires %s' % (rpm.name, name))


if __name__ == '__main__':
    # The text checks always run. Without rpmspec the parsed checks cannot, which ctest reports
    # as a skip (exit status 77) once the text checks passed.
    have_rpmspec = shutil.which('rpmspec') is not None
    suite = unittest.defaultTestLoader.loadTestsFromTestCase(SpecText)
    suite.addTests(unittest.defaultTestLoader.loadTestsFromTestCase(DependencyGenerator))
    if have_rpmspec:
        suite.addTests(unittest.defaultTestLoader.loadTestsFromTestCase(SpecParsed))
        suite.addTests(unittest.defaultTestLoader.loadTestsFromTestCase(BuildScript))
        suite.addTests(unittest.defaultTestLoader.loadTestsFromTestCase(SpecBuiltWithStub))
    result = unittest.TextTestRunner().run(suite)
    if not result.wasSuccessful():
        sys.exit(1)
    if not have_rpmspec:
        print('SKIP: needs rpmspec for the parsed checks')
        sys.exit(77)
