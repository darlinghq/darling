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
* `native`: the Linux part (`DARLING_BUILD_MACHO=OFF`, component `core_native`).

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

## Store

One GitHub release per group and slice, `ci--<group>-<slice>`, with the packs `<unit>.<slice>.<key>.tar.zst`.
Releases are made and written only by pushes to the default branch (or where `SUBREPO_PUBLISH_BRANCHES` is `true`).
A pull request from a fork, or any other run, reads the store of the repository it targets (the downloads are
public) and builds what is missing inside the run, handing units to later jobs as artifacts; it never publishes.
The token of a job may make 1000 API requests an hour: a cold run publishes about a thousand packs, so publishing
is by group and waits for the limit to be reset when it is reached. A release holds at most 1000 assets.

## Reading a run

The plan job lists every unit and slice with `store hit` or `miss` in its summary, and uploads `plan.json`
(`entries`: unit, slice, layer, key, whether it hit; `pipelines`: the jobs of each slice by layer and shard). A build
job prints its units, key and the size of each pack. The collect job prints where each unit came from (`store`,
`built in this run`) and uploads `debs-subrepo`: the packages, the file list of each, `package-list.txt` and the plan.
Compare it with the packages of the legacy workflow by package names, file lists and the slices of the Mach-O files
(`lipo -archs`).

## Measured

Numbers of a fork of this repository on GitHub-hosted `ubuntu-latest` runners; "not measured" where it is so.

| What | Wall clock |
|---|---|
| Legacy build (`actions.yaml`) of this tree, cold | did not finish in the 320 minutes the job is allowed; 4 h 39 min on the run it was compared with, a different tree |
| This workflow, nothing stored, in the build image | 2 h 27 min and 2 h 32 min (two runs, 943 units and slices built, no store writes) |
| The same before the frameworks were units (205 entries, no image) | 2 h 08 min and 2 h 20 min |
| This workflow, part of the packs stored (the runner image had changed, 691 of 943 built) | 2 h 11 min |
| This workflow, everything stored (warm) | plan 45 s; the run did not complete, its collect job failed after 5 min 50 s, so a passing warm run was not measured |
| One comment in one framework | not measured |

Of a cold run, the layers before `rest` take about 1 h 30 min of the slowest slice and `rest` (one job per slice) 22 to 52
minutes after them; the collect job takes 9 to 12 minutes. Setting up a job in the build image takes 25 s on average;
the apt step it replaces took 3 to 4 min on average and up to 29 min.

## Build image

`ci/Debian.Dockerfile` is the runner's Ubuntu release (pinned by digest) with LLVM, cmake and the build
dependencies of `debian/control`. `build-image.yaml` builds it with BuildKit and pushes it to the container registry of
the repository, tagged by a hash of `debian/control` and the Dockerfile, when a push changes either; a run
that finds the tag uses it, and the key of a unit names the tag instead of the runner image. The unit jobs run in it
(`container:`) and skip the apt step. A pull request never logs in or pushes: it uses the image a push made, and
without one the jobs install the dependencies as before. The plan job and the collect job stay on the runner.

## Known limits

* Setup of a job (submodule checkout, restoring the dependencies) is several minutes and dominates the small shards.
* The Linux part and the Swift overlays of arm64 lack dependencies between their targets and sometimes need a
  second run of ninja in a job.
* `rest` imports every unit: the packs of all units are downloaded by its job.
