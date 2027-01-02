<p align=center>
  <a href="https://darlinghq.org/">
    <img alt="Darling logo" src="https://darlinghq.org/img/darling250.png">
  </a>
</p>

---

<p align=center>
  <a href="https://github.com/darlinghq/darling/releases/latest">
    <img alt="Darling Latest Release" src="https://img.shields.io/badge/latest-release-0688CB.svg">
  </a>
  <a href="https://github.com/darlinghq/darling/blob/master/LICENSE">
    <img alt="License" src="https://img.shields.io/badge/license-GNU_GPL_3.0-E44E4A.svg">
  </a>
  <a href="https://opencollective.com/darlinghq">
    <img alt="Donate" src="https://img.shields.io/badge/%24-donate-FF813F.svg">
  </a>
</p>

## Quick links

[Website](https://darlinghq.org/) &bull;
[Community Discord](https://discord.gg/XRD3mQA) &bull;
[Bug Tracker](https://github.com/darlinghq/darling/issues) &bull;
[AppDB](https://appdb.darlinghq.org) &bull;
[Blog](https://blog.darlinghq.org) &bull;
[Nightly builds](https://downloads.darlinghq.org/#/nightly/)

## Introduction

Darling is a runtime environment that allows running macOS applications on Linux 
without a virtual machine. It consists of a Mach-O binary loader and a userspace 
kernel server (darlingserver) that implements macOS's Mach IPC, POSIX, and Darwin 
syscall interfaces on top of Linux — along with reimplementations of Apple's 
frameworks, such as Foundation, AppKit (based on Cocotron), CoreAudio, and CoreFoundation.

Darling's low-level components (XNU, libSystem, Security) are based on [Apple's open-source](https://github.com/apple-oss-distributions) releases.
Higher-level frameworks are being actively reimplemented, with many CLI tools 
already functional. GUI application support is in active development, backed by 
an AppKit implementation and an initial Metal backend powered by Vulkan translation.

The code of Darling is licensed under [GNU GPL 3.0](https://github.com/darlinghq/darling/blob/master/LICENSE). Individual submodules may be licensed differently, as indicated within each of them.

The 68k engine that runs classic Mac OS applications builds on [Moira](https://github.com/dirkwhoffmann/Moira), a Motorola 68000 to 68040 emulator by Dirk W. Hoffmann, licensed under the MIT License (its floating-point code includes excerpts of SoftFloat, BSD-3-Clause).

## Sponsors

Darling is made possible in part by our sponsors. Sponsors support the project either financially or by providing access to AI tools, such as LLM subscriptions or usage allowances for our developers.

<p align=center>
  <a href="https://totalhardwaredomination.uk/" title="Total Hardware Domination">
    <img alt="Total Hardware Domination (THD Systems)" src="https://darlinghq.org/img/sponsors/thd.png" width="128">
  </a>
</p>

Interested in sponsoring Darling? [Support us on Open Collective](https://opencollective.com/darlinghq) or [get in touch on Discord](https://discord.gg/XRD3mQA).

## Install

The recommended way to install Darling is a [nightly build](https://downloads.darlinghq.org/#/nightly/), prebuilt for x86-64 and arm64. See [Installing Darling](https://docs.darlinghq.org/build-instructions.html#install-a-nightly-build) for the libraries it needs and the installation steps.

Official packages for some distributions are available under [releases](https://github.com/darlinghq/darling/releases). They are updated less often.

### Community Packages

> [!CAUTION]
> **These packages are neither maintained nor vetted by the Darling team.**\
> Use them at your own risk.

For a list of community packages, see the [Community Packages](https://docs.darlinghq.org/community/packages.html) section in the Darling documentation.

### Optional: fingerprint and password prompts

Mac programs can ask the user to confirm an action with a finger or a password (LocalAuthentication, Touch ID on a Mac). Darling passes the question to the host. Without the services below, programs are told that it is not available.

- **fprintd** (package `fprintd` on Arch Linux and on Debian) checks the finger. It needs a reader that libfprint supports and a finger enrolled for your user, with your desktop's settings or `fprintd-enroll`.
- **polkit** (`polkit` on Arch Linux, `polkitd` on Debian) asks for the password, with the dialog of your desktop's polkit agent. It has to know Darling's action, `org.darlinghq.darling.authenticate-user.policy`, which is installed in `<prefix>/share/polkit-1/actions`. polkit reads `/usr/share/polkit-1/actions` and, in newer versions such as 126, `/usr/local/share/polkit-1/actions`, `/etc/polkit-1/actions` and `/run/polkit-1/actions`. For any other prefix, copy the file, for example:

  ````
  sudo install -Dm644 /opt/darling/share/polkit-1/actions/org.darlinghq.darling.authenticate-user.policy -t /etc/polkit-1/actions
  ````

This only confirms that you are present. Keychain items and administrator actions ask no more than before. Details: [src/localauthentication-agent/README.md](src/localauthentication-agent/README.md).

## Build Instructions

For build instructions, visit [Darling Docs](https://docs.darlinghq.org/build-instructions.html).

### Swift toolchain (Combine.framework and the other Swift overlays)

`Combine.framework` and the other Swift SDK overlays (`libswiftFoundation`, `libswiftDispatch`, CryptoKit and more) are built from the `src/external/swift` submodule with a Linux Swift toolchain. Without one, CMake configures with a warning, skips all of them, and the install has no `/System/Library/Frameworks/Combine.framework`: applications that link Combine then fail to start with `Library not loaded: /System/Library/Frameworks/Combine.framework/Versions/A/Combine`.

- Install the Linux Swift release named in `src/external/swift/version.txt` (6.3 or newer is accepted), for example `swift-6.3.3-RELEASE-debian12.tar.gz` (`-debian12-aarch64` on aarch64) from [swift.org](https://www.swift.org/install/linux/) (the archives are at [download.swift.org](https://download.swift.org)), unpack it and configure with `-DSWIFT_TOOLCHAIN=<unpacked directory>`. Without that option, `$SWIFT_TOOLCHAIN`, `/opt/swift-*`, `/usr/local/swift*` and `PATH` are searched.
- Initialise the `src/external/swift-foundation` and `src/external/swift-cmark` submodules, which the Foundation overlay needs.
- Optional: with the `src/external/swift-runtime` submodule, CMake 3.29 or newer and Ninja (package `ninja-build` on Debian and Ubuntu, `ninja` on Arch Linux; needed even when Darling itself is built with Make), the Swift runtime `libswiftCore.dylib` is compiled from source too, which makes Swift programs that load many libraries start faster. Otherwise CMake prints a line that says what is missing and the prebuilt one is installed. `-DDARLING_SWIFT_RUNTIME=ON` makes that an error, `OFF` always installs the prebuilt one.
- `-DSWIFT_TOOLCHAIN_REQUIRED=ON` turns the warning into a configure error, for scripted and CI builds. `-DSWIFT_TOOLCHAIN=OFF` skips the overlays on purpose, without a warning.
- The build never downloads anything: neither the toolchain nor sources. Everything it compiles is in a submodule.

### SwiftUI.framework

`SwiftUI.framework` and `SwiftUICore.framework`, which it re-exports, are built from [OpenSwiftUI](https://github.com/OpenSwiftUIProject/OpenSwiftUI) and its support libraries, which are the submodules `src/external/OpenSwiftUI`, `OpenAttributeGraph`, `OpenRenderBox`, `OpenObservation`, `OpenCoreGraphics`, `swift-log` and `swift-runtime-headers` (Darling's changes to them are commits on their `master` branches; see `src/external/swift/overlays/OpenSwiftUI/README.md`). It needs the Swift toolchain above and a build with a 64-bit slice (x86_64, arm64 or both; the libraries are fat). The `SwiftUI` workflow builds it for both and uploads it. `-DDARLING_BUILD_OPENSWIFTUI=AUTO` (the default) builds it when both are there and the submodules are checked out (`git submodule update --init --jobs 8`), and otherwise prints one line that says what is missing; `ON` makes that an error and `OFF` leaves it out.

### PowerPC programs

On x86_64 hosts, Darling can also run 32-bit PowerPC programs. Configure with `-DDARLING_PPC=ON -DDARLING_PPC_TOOLCHAIN=<toolchain directory> "-DDARLING_EMU_GUESTS=i386;ppc"`; both options are needed. The ppc slice of the libraries is compiled with a GCC cross toolchain: a prebuilt GCC 16.2 `powerpc-apple-darwin8` toolchain for x86_64 Linux (a vanilla GCC build, no extra patches) can be downloaded [here](https://drive.google.com/file/d/1ZdFJiaKQojiN4alG930mXuwp7lJQrL31/view?usp=drivesdk). See [PowerPC (ppc) Programs](https://docs.darlinghq.org/build-instructions.html#powerpc-ppc-programs) in the build instructions for details.

## Usage

### Prefixes

Darling has support for DPREFIXes, which are very similar to WINEPREFIXes. They are virtual “chroot” environments with a macOS-like filesystem structure, where you can install software safely. The default DPREFIX location is `~/.darling`, but this can be changed by exporting an identically named environment variable set to an absolute path. A prefix is automatically created and initialized on first use.

Please note that we use `overlayfs` for creating prefixes, and it doesn't work with every filesystem. In particular, it can't be used on NFS or eCryptfs, which some encrypted home directories use. When the overlay can't be mounted, Darling offers to use `fuse-overlayfs` or a copy of the system image instead. See [File System Support](https://docs.darlinghq.org/common-issues.html#file-system-support).

### Prefix commands

`darling prefix` works on a prefix without starting a container:

````
$ darling prefix create ~/my-prefix
$ darling prefix detect ~/my-prefix
/home/user/my-prefix: a Darling prefix (initialized), made by master @ abc1234
$ darling prefix update            # the setup steps again, for a prefix an older build made
$ darling prefix delete --force    # remove the prefix and its work directory
````

`create` does the prefix part of a normal start and stops there, `update` is the `wineboot -u` of
Darling (and gives a prefix made before the marker file existed one), and `delete` needs `--force`,
refuses while the prefix has a running container, and only ever removes a directory that is a Darling
prefix. `detect` answers for any directory — including a prefix an older launcher made, which carries
no marker file — and exits non-zero for anything that is not a Darling prefix, so it can be used in a
test. `--json` prints one object for scripts, and the directory may be given on its own or as
`--prefix DIRECTORY`.

### Status

`darling status` reports what the launcher is, where it is installed, which mode it would run in, and
what would stop it, without creating or changing anything: it reads the prefix, the system image and
the host, and it answers in the situations where starting a container is refused. `--json` prints it
as one JSON object for launchers and scripts (`darling --version --json` prints the same document).
Inside a Flatpak application sandbox the `sandbox` object names it, and what the sandbox refuses is
said in the warnings:

````
$ darling status --json
{
  "schema": 1,
  "darling": { "branch": "master", "commit": "c3c9276", "install_prefix": "/opt/darling", … },
  "mode": { "selected": "rootless", "reason": "DARLING_ROOTLESS", "privilege": "unprivileged" },
  "host": { "userns_allowed": true, … },
  "sandbox": { "type": null, … },
  "prefix": { "path": "/home/user/.darling", "state": "initialized", "fs_mode": { … } },
  "image": { "path": "/opt/darling/libexec/darling", "slices": ["i386", "x86_64", "ppc", "arm64"], … },
  "container": { "running": false, … },
  "warnings": []
}
````

### Hello world

Let's start with a Hello world:

````
$ darling shell echo Hello world
Hello world
````

Congratulations, you have printed Hello world through Darling's OS X system call emulation and runtime libraries.

### Installing software

#### Working with `.pkg` files

You can install `.pkg` packages with the installer tool available inside shell. It is a somewhat limited cousin of OS X's installer:

```sh
$ darling shell
Darling [~]$ installer -pkg mc-4.8.7-0.pkg -target /
```

> Darling does not support installing [`.mpkg`](https://github.com/darlinghq/darling/issues/1662) files yet

The Midnight Commander package from the above example is [available for download](https://darling-misc.s3.eu-central-1.amazonaws.com/mc-4.8.7-0.pkg).

You can uninstall and list packages with the `uninstaller` command.

#### Working with DMG images

DMG images can be attached and detached from inside `darling shell` with `hdiutil`. This is how you can install Xcode along with its toolchain and SDKs (note that Xcode itself doesn't run yet):

```sh
Darling [~]$ hdiutil attach Xcode_7.2.dmg
/Volumes/Xcode_7.2
Darling [~]$ cp -r /Volumes/Xcode_7.2/Xcode.app /Applications
Darling [~]$ export SDKROOT=/Applications/Xcode.app/Contents/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX10.11.sdk
Darling [~]$ echo 'void main() { puts("Hello world"); }' > helloworld.c
Darling [~]$ /Applications/Xcode.app/Contents/Developer/Toolchains/XcodeDefault.xctoolchain/usr/bin/clang helloworld.c -o helloworld
Darling [~]$ ./helloworld
Hello world
```

Congratulations, you have just compiled and run your own Hello world application with Apple's toolchain.

#### Opening files from the Linux desktop

The GUI package adds Finder (Darling) and System Preferences (Darling) to the Linux applications
menu. These launchers and the packaged disk-image handler use the default Darling prefix
(`~/.darling`). For a custom Darling installation outside the desktop's data search path, add
its `share` directory to `XDG_DATA_DIRS`.

`darling open` opens files of the host in Darling, as `open` does inside it. A disk image is mounted by DiskImageMounter (after you accept its licence agreement, if it has one) and its window is shown in Finder:

```sh
$ darling open ~/Downloads/SomeApp.dmg
```

Darling installs a desktop entry for disk images, "Disk Image Mounter (Darling)", so that file managers offer it under "Open With". To make it what a double-click on a `.dmg` does:

```sh
$ xdg-mime default org.darlinghq.Darling.DiskImageMounter.desktop application/x-apple-diskimage
```

#### Running macOS binaries directly (optional)

Darling ships a host-facing [binfmt_misc](https://www.kernel.org/doc/html/latest/admin-guide/binfmt-misc.html)
configuration in `share/darling/binfmt/darling.conf`. It is not enabled by default: the
`lib/binfmt.d/darling.conf` is for binaries already inside a container and must not be used on the
host. With systemd-binfmt, opt in with:

```sh
$ sudo install -Dm644 /usr/local/share/darling/binfmt/darling.conf /etc/binfmt.d/darling-host.conf
$ sudo systemctl restart systemd-binfmt
```

Replace `/usr/local` with your installation prefix. Do not register this file together with the
in-container `lib/binfmt.d/darling.conf`: both match the same magics, and only one interpreter can win.
If your distribution installed that file under `/usr/lib/binfmt.d`, remove it first. The host handler
also serves guest `execve()` calls, so containers keep working. A 64-bit, 32-bit or fat Mach-O
executable can now be run directly; if no container is running, the handler starts one. Remove the
file from `/etc/binfmt.d` and restart systemd-binfmt to undo this. On a host without systemd, the same
lines can be written to `/proc/sys/fs/binfmt_misc/register` as root.

#### Desktop entries for installed apps

`darling-desktop sync` creates menu entries for the GUI apps registered with LaunchServices in
the default Darling prefix (`~/.darling`):

```sh
$ darling-desktop sync
```

Re-run sync after installing, moving or removing apps. It uses the running guest, starting it
if needed, and writes to `$XDG_DATA_HOME/applications` (normally `~/.local/share/applications`).
Use `darling-desktop clean` to remove its generated entries. All three commands accept `--output-dir`
and `--prefix`. The latter selects the Darling installation directory. Older scan-based entries
can be removed manually from the applications directory.

`darling-desktop list` prints the same applications without changing anything — as text, or with
`--json` as one object for launchers, each app carrying its bundle identifier, its guest path, the
identity `darling-desktop launch` takes, whether its entry is published, and whether Darling
publishes it itself:

````
$ darling-desktop list --json
{
  "schema": 1,
  "prefix": "/opt/darling",
  "scope": "7b4e…",
  "output_dir": "/home/user/.local/share/applications",
  "apps": [
    {
      "name": "Viewer",
      "bundle_id": "org.example.viewer",
      "path": "/Applications/Viewer.app",
      "app_id": "9f2c…",
      "entry": "/home/user/.local/share/applications/org.darlinghq.Darling.App.h9f2c….desktop",
      "published": true,
      "packaged": false
    }
  ]
}
````

Generated entries start the selected bundle in a new instance. To open a document with a specific
app, use `darling open -a`:

```sh
$ darling open -a TextEdit ~/Documents/notes.txt
```

Darling also installs generic desktop entries and shared MIME information for Mach-O executables
and `.app` bundles so file managers can offer Darling for them.

#### Working with XIP archives

Xcode is now distributed in `.xip` files. These can be installed using `unxip`:

```sh
cd /Applications
unxip Xcode_11.3.xip
```

### Debugging GUI applications

`darling-uidebug` (see `src/tools/darling-uidebug/README.md`) is an opt-in inspector for AppKit
applications. It is not built by default: configure with `-DDARLING_BUILD_UIDEBUG=ON`. It prints the window and view tree with screen coordinates, lists controls that are
hidden, transparent or covered, renders a window two ways to tell whether a blank window is blank
because nothing is drawn or because the picture does not reach the screen, sends clicks, outlines
views, traces actions and events, and writes crash and freeze logs. It does nothing unless started
with `darling-uidebug run <program>` or `DARLING_UIDEBUG=1`.

### Debugging with Valgrind

`darling-valgrind` runs a guest program under the host's Linux
[Valgrind](https://valgrind.org/) through mldr's external emulator backend. Install Valgrind from
your distribution first; it is optional and only this tool needs it.

```sh
$ darling-valgrind --tool=memcheck -- /bin/ls -l
$ darling-valgrind --leak-check=full --log-file=vg.log /bin/cat /etc/hosts
```

Valgrind options go before `--`; the guest program and its arguments follow `--` (the first
non-option argument also starts the program). Valgrind instruments mldr and the Mach-O program and
libraries it loads in the same process. The guest continues to make Linux syscalls, which Valgrind
understands. `DARLING_LAUNCHER` selects the launcher (default `darling` in `PATH`), `VALGRIND`
selects the Valgrind executable (default `valgrind` in `PATH`), and `VALGRIND_LIB` is passed
through when set.

The host runs the guest architecture directly: x86_64 programs on an x86_64 host and arm64
programs on an aarch64 host. Programs that mldr emulates in-process (i386 on x86_64) are not
covered. Memory darlingserver writes into a process outside a syscall (for example the code
signing state returned over RPC) has not yet been marked defined to Valgrind, so Valgrind may
report such values as uninitialised.
