# Unit-based CI

A second way to build the Debian packages of Darling, next to `.github/workflows/actions.yaml` (which it does not
change and does not replace): the tree is cut into *units*, each unit is built once per slice (x86_64, arm64, i386),
stored, and restored by every later run whose inputs did not change. The workflow `subrepo-collect.yaml` assembles
the packages (`debs-subrepo`) from the stored units with `debian/rules` in prebuilt mode
(`DARLING_PREBUILT_TREES`, `tools/debian/make-deb --prebuilt DIR`). It publishes no package: the artifact is there to
be compared with `debs` of the legacy workflow.

## Files

| File | What it is |
|---|---|
| `units.json` | the units, the CMake flags of every job, the number of shards of each group |
| `frameworks.json` | the units of `src/frameworks`, `src/private-frameworks`, the clusters, what each links against, and what the rest of the tree builds (made by `gen_frameworks.py` from a target dump) |
| `costs.json`, `shards.json` | the measured cost of a unit and its shard (see Shards) |
| `subrepo_ci.py` | the helper every step calls (plan, build, pack, restore, merge, publish) |
| `compare_debs.py` | compares two sets of packages: names, file lists, the slices of each Mach-O file |
| `.github/workflows/subrepo-collect.yaml` | plan, one pipeline per slice, collect |
| `.github/workflows/subrepo-arch.yaml`, `subrepo-build.yaml` | the layers of one slice, and the job of one shard |
| `.github/workflows/build-image.yaml`, `ci/Debian.Dockerfile` | the image the unit jobs run in (see Build image) |
| `cmake/darling_unit.cmake` | `darling_add_unit()`, `darling_export_unit()`: CMake side of a unit |
| `tests/subrepo-ci.py`, `tests/darling-unit.cmake` | tests of both sides |

## Units

A unit is one or more directories of the build added with `darling_add_unit(<unit> <dir>)` (a plain
`add_subdirectory()` unless the unit is imported). Kinds:

* `host-tools`: ld64, ar, lipo, adhoc-sign ... (`DARLING_PREBUILT_TOOLS_DIR`), one per slice.
* `sysroot` (`buildtree`): libSystem and the directories it links in a cycle (`add_circular`); the cycle cannot be
  cut, so it is one unit. `core-install` is the install of the same directories.
* `unit`: a directory of a subrepo, of `src/frameworks` or `src/private-frameworks`, or a cluster of directories
  that link each other in a cycle (`gui-cluster`: Cocotron, Metal and five frameworks; `security`: Security,
  SecurityTokend, SmartCardServices). Its pack has two parts: the build files that later units link against
  (`buildtree/`, imported by `DARLING_PREBUILT_UNITS`) and its install trees by component (`install/`).
* `rest`: whatever is not a unit; it imports every unit and builds and installs the remainder.
* `native`: the Linux part (`DARLING_BUILD_MACHO=OFF`, component `core_native`), built per Linux host architecture
  (`amd64` on `ubuntu-latest`, `arm64` on `ubuntu-24.04-arm`).

A job of a unit configures the whole tree with the units it depends on imported (their targets exist as imported
targets at the files an earlier job left in the same build directory), builds the targets of its own directories
(`units/<unit>.targets`), and packs them. Without a listed dependency a unit still builds: what it links against and
was not restored is built in its job, which costs time and never correctness. `frameworks.json` is made from a target
dump of a configure (`tools/dump_targets.cmake`) by `gen_frameworks.py`, which refuses a cycle between units.

## Keys, reuse, invalidation

The key of a unit and slice is a hash of

* the git id of each path of the unit (a tree of the superproject, or the commit of the submodule it is in);
* the keys of the units it depends on (`hard`), so a change reaches exactly the units downstream of it;
* the slice, the runner image and `debian/control` (the build dependencies), the CMake flags of `units.json`
  (`cmake_args`), the definition of the unit in `units.json` (including its group and slices), `salt` and
  `pack_version`;
* for units built with the CMake files of the tree: the git ids of `cmake`, `CMakeLists.txt`, `src/CMakeLists.txt`,
  `src/include`, the SDK header directories and `debian/control` (`global_paths`).

Not in the key: the shard and the job a unit is built in, the layer, the run, the helper script. A fix to the way
a unit is packed or merged must bump `pack_version` (that invalidates every stored unit); an edit of the script that
does not change what is stored (a message, the plan) must not.

What invalidates every key: a change under `global_paths`, a new runner image (the image version is part of the
environment), a change of `cmake_args`, `salt`, `pack_version`, and the format of the unit definitions
(`expand_*` in the script adds fields to what is hashed). Runner image drift between the plan and a build job is
handled by the build job taking the key from the plan.

What is reused: per unit, never per layer. The plan asks the store (one release listing per group and slice) which
packs exist; a unit that hits is not built, a shard whose units all hit is no job, and a layer without jobs is
skipped, so a run with everything stored pays no setup. A change in one framework changes its key and those of the
units that list it as a dependency, and nothing else; `rest` is keyed by the directories it builds and the units it
links against, not by `src` as a whole.

## Layers, shards, slices

The layer of a unit is one more than the deepest unit it depends on, capped (`MAX_LAYERS`): the units at the cap
build what they link against that is at their own layer. A job restores the units of earlier layers it needs and
nothing else. `rest` is the last layer.

Each slice is a pipeline of its own (`subrepo-arch.yaml`): a layer waits for the layers before it of its slice only,
and stops when one of them failed. No unit imports the output of another slice. Only the collect job joins them.

The units of a group and layer are cut into shards, one job per shard. The shard of a unit is fixed in
`shards.json` (computed once from `costs.json` by `subrepo_ci.py shards`, the dearest unit into the lightest shard,
and committed): adding, removing or rebuilding other units never moves a unit to another shard, so a change costs
at most the setup of the shard jobs that have a missing unit. A unit that is not in the file gets a shard from a hash
of its name. `costs.json` comes from the compile times of a legacy build log; regenerate both files when the cost
of the tree has changed enough to unbalance the shards.

### Hierarchy (326 units, 944 `(unit, slice)` entries, 59 cold build jobs)

```mermaid
flowchart TD
    A["approval"] --> IMG["image: .github/workflows/build-image.yaml (amd64 + arm64 GHCR tags)"]
    IMG --> PLAN["plan: 326 units / 944 (unit, slice) keys vs store releases"]

    PLAN --> X_L0
    PLAN --> A_L0
    PLAN --> I_L0
    PLAN --> NAT

    subgraph X86 ["Slice x86_64 pipeline (19 jobs cold)"]
        X_L0["Layer 0: leaf-bootstrap 0 (toolchain)"]
        X_L1["Layer 1: leaf-bootstrap 0 (sysroot + core-install)"]
        X_L2["Layer 2: cli shards 0-1 (46 units) + fw shards 0-3 (211 units)"]
        X_L3["Layer 3: cli shards 0-1 (9 units) + fw shards 2-3 (9 units)"]
        X_L4["Layer 4 (cap): cli shards 0-1 (16 units) + fw shards 0-3 (30 units: fw-CoreServices, security, gui-cluster, ...)"]
        X_L5["Layer 5: rest 0 (remaining dirs, imports all units)"]
        X_L0 --> X_L1 --> X_L2 --> X_L3 --> X_L4 --> X_L5
    end

    subgraph ARM ["Slice arm64 pipeline (19 jobs cold)"]
        A_L0["Layer 0: leaf-bootstrap 0 (toolchain)"]
        A_L1["Layer 1: leaf-bootstrap 0 (sysroot + core-install)"]
        A_L2["Layer 2: cli shards 0-1 + fw shards 0-3"]
        A_L3["Layer 3: cli shards 0-1 + fw shards 2-3"]
        A_L4["Layer 4 (cap): cli shards 0-1 + fw shards 0-3"]
        A_L5["Layer 5: rest 0"]
        A_L0 --> A_L1 --> A_L2 --> A_L3 --> A_L4 --> A_L5
    end

    subgraph I386 ["Slice i386 pipeline (19 jobs cold)"]
        I_L0["Layer 0: leaf-bootstrap 0 (toolchain)"]
        I_L1["Layer 1: leaf-bootstrap 0 (sysroot + core-install)"]
        I_L2["Layer 2: cli shards 0-1 + fw shards 0-3"]
        I_L3["Layer 3: cli shards 0-1 + fw shards 2-3"]
        I_L4["Layer 4 (cap): cli shards 0-1 + fw shards 0-3"]
        I_L5["Layer 5: rest 0 (libs + fat exes only)"]
        I_L0 --> I_L1 --> I_L2 --> I_L3 --> I_L4 --> I_L5
    end

    subgraph NATIVE ["Linux native host builds (2 jobs cold)"]
        NAT["native: amd64 (ubuntu-latest) + arm64 (ubuntu-24.04-arm)"]
    end

    NAT_PKG["collect-native-arm64: restore 1 native arm64 pack -> package darling-core-native_arm64.deb"]
    NAT --> NAT_PKG

    STORE[("GitHub Releases store: ci--leaf-bootstrap-*, ci--native-{amd64,arm64}, ci--cli-*, ci--fw-*, ci--rest-*")]

    PLAN -. "list existing packs" .-> STORE
    X86 -. "read hits / publish misses" .-> STORE
    ARM -. "read hits / publish misses" .-> STORE
    I386 -. "read hits / publish misses" .-> STORE
    NATIVE -. "read hits / publish misses" .-> STORE
    STORE -. "restore native arm64" .-> NAT_PKG

    X_L5 --> COL
    A_L5 --> COL
    I_L5 --> COL
    NAT_PKG --> COL
    STORE -. "restore cached packs" .-> COL

    COL["collect: restore 940 packs (excludes 3 sysroot buildtree + 1 native arm64) -> lipo merge -> packaging test -> make-deb --prebuilt -> amd64 + arm64 overlap tests -> 23 DEBs"]
```

| Layer | Group(s) | Units | Cold jobs | Key examples |
|---|---|---:|---:|---|
| Native | `native` | 1 (2 host arches) | 2 (`amd64`, `arm64`) | `native` (`darling-core-native` for Linux `amd64` and `arm64`, parallel with slices) |
| 0 | `leaf-bootstrap` | 1 | 1 / slice | `toolchain` |
| 1 | `leaf-bootstrap` | 2 | 1 / slice | `sysroot` (`buildtree`), `core-install` |
| 2 | `cli` (2 shards), `fw` (4 shards) | 46 + 211 | 6 / slice | leaf CLI tools/libs and 211 public/private frameworks (`fw-AVFAudio`, `fw-Accelerate`, `fw-DiskArbitration`, ...) |
| 3 | `cli` (2 shards), `fw` (2 active shards) | 9 + 9 | 4 / slice | `libcxx`, `libarchive`, `file`, `fw-CloudKit`, `fw-OpenDirectory`, `fw-WebKit` |
| 4 (cap) | `cli` (2 shards), `fw` (4 shards) | 16 + 30 | 6 / slice | `IOKitUser`, `fw-CoreServices`, `security` cycle cluster, `gui-cluster` (Cocotron/Metal/AppKit cycle) |
| 5 | `rest` | 1 | 1 / slice | WebKit/Swift/Perl/Python/Ruby/xnu/darlingserver/tests and remaining directories |

## Store

One GitHub release per group and slice, `ci--<group>-<slice>`, with the packs `<unit>.<slice>.<key>.tar.zst`.
Releases are made and written only by pushes to the default branch (or where `SUBREPO_PUBLISH_BRANCHES` is `true`).
A pull request from a fork, or any other run, reads the store of the repository it targets (the downloads are
public) and builds what is missing inside the run, handing units to later jobs as artifacts; it never publishes.
The token of a job may make 1000 API requests an hour: a cold run publishes about a thousand packs, so publishing
is by group and waits for the limit to be reset when it is reached. A release holds at most 1000 assets.

## Reading a run

The plan job lists every unit and slice with `store hit` or `miss` in its summary, and uploads `plan.json`
(`entries`: unit, slice, layer, key, whether it hit; `pipelines`: the Mach-O jobs of each slice by layer and shard;
`native`: the Linux host native jobs for `amd64` and `arm64`). A build
job prints its units, key and the size of each pack. The collect job prints where each unit came from (`store`,
`built in this run`) and uploads `debs-subrepo`: the packages, the file list of each, `package-list.txt` and the plan.
Compare it with the packages of the legacy workflow by package names, file lists and the slices of the Mach-O files
(`lipo -archs`).

## Measured

Numbers of a fork of this repository on GitHub-hosted `ubuntu-latest` (and `ubuntu-24.04-arm` for `arm64` native/image) runners.

| What | Wall clock |
|---|---|
| Legacy build (`actions.yaml`) of this tree, cold | did not finish in the 320 minutes the job is allowed; 4 h 39 min on the run it was compared with, a different tree |
| This workflow, nothing stored, in the build image (no store writes) | 2 h 27 min and 2 h 32 min (two runs, 943 units and slices built) |
| The same before the frameworks were units (205 entries, no image) | 2 h 08 min and 2 h 20 min |
| This workflow, part of the packs stored (runner image changed, 691 of 943 built, no image) | 2 h 11 min |
| This workflow, part of the packs stored in the build image (105 of 943 built, publishing on) | 1 h 55 min 37 s (collect 15 min 04 s) |
| This workflow, native `amd64` + `arm64` plus `rest` (5 of 944 built, building `arm64` image) | 51 min 51 s (`image-arm64` 8 m 47 s, `native` 3 m 36 s to 3 m 56 s, `collect-native-arm64` 54 s, `rest` 29-30 m, `collect` 11 m 43 s, 23 DEBs) |
| This workflow, everything stored (warm, in the build image, 22 DEBs / 23 DEBs with `arm64` native) | 20 min 01 s (943/943 hits, collect 18 m 53 s) and 17 min 10 s (944/944 hits, `image` 7 s, `image-arm64` 9 s, `collect-native-arm64` 1 m 06 s, `collect` 14 m 28 s) |
| One comment in a leaf framework with dependents (`fw-AVFAudio`, publishing off) | 42 min 36 s (933 hits, 10 misses: `fw-AVFAudio`, `fw-AVFoundation`, `fw-QTKit`, `native`; layers 1, 3, 5 skipped; collect 13 min 07 s) |
| One comment in a low-layer framework near the root (`fw-DiskArbitration`, publishing off) | 1 h 31 min 03 s (871 hits, 72 misses: 25 units incl. `gui-cluster`, `security`, `rest`, `native`; layers 0-4 20-24 min, `rest` 36-50 min, collect 17 min 31 s) |

Of a cold run, the layers before `rest` take about 1 h 30 min of the slowest slice and `rest` (one job per slice) 22 to 52
minutes after them; the collect job takes 9 to 19 minutes (longer when restoring all 940 non-buildtree packs from the store). Setting up
a job in the build image takes 25 s on average; the apt step it replaces took 3 to 4 min on average and up to 29 min.

## Build image

`ci/Debian.Dockerfile` is the runner's Ubuntu release (pinned by a multi-arch digest covering `amd64` and `arm64`) with
LLVM, cmake and the build dependencies of `debian/control`. `build-image.yaml` builds both `amd64` (`ubuntu-latest`,
tag `:<hash>`) and `arm64` (`ubuntu-24.04-arm`, tag `:<hash>-arm64`) with BuildKit and pushes them to the container
registry of the repository, tagged by a hash of `debian/control` and the Dockerfile, when a push changes either; a run
that finds the tag uses it, and the key of a unit names the tag instead of the runner image. The unit jobs and
`collect-native-arm64` run in the matching container (`container` or `container-arm64`) and skip the apt step. A pull
request never logs in or pushes: it uses the images a push made, and without one the jobs install the dependencies as
before. The `plan` job and the main `collect` job stay on the runner.

## Known limits

* Setup of a job (submodule checkout, restoring the dependencies) is several minutes and dominates the small shards.
* The Linux part and the Swift overlays of arm64 lack dependencies between their targets and sometimes need a
  second run of ninja in a job.
* `rest` imports every unit: the packs of all units are downloaded by its job.

## Linux part per distribution

`.github/workflows/nightly-native.yaml` builds `core_native` (`DARLING_BUILD_MACHO=OFF`) with `nightly-native.sh` in
containers of Ubuntu 26.04, Debian 13, Fedora 44 and 45 and Arch, on x86_64 and arm64. It builds the commit of the
run, when started by hand or called by another workflow. Each job uploads `core_native.tar` (a tar keeps the file
modes) as the artifact `native-<distro>-<X64|ARM64>`.

## Nightly packages

`.github/workflows/nightly-packages.yaml` packages a commit for these distributions, installs
each set in a clean container, starts Darling twice, and publishes what passed, one tar per distribution and CPU, to
the pre-release `nightly`, every night or by hand. The Mach-O files name the sonames of the host's FFmpeg, libjpeg
and LLVM, so `nightly-macho.sh` builds them once on Ubuntu 26.04, then for each other distribution puts that one's
development files in place, rebuilds what depends on them and checks the FFmpeg, libjpeg and LLVM names. A second publish on the same day carries the same package version, so package managers don't upgrade to it. The project also publishes a
daily archive for Ubuntu 26.04 at https://downloads.darlinghq.org/#/nightly/.
