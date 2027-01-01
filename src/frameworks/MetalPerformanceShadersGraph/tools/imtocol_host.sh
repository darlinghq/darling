# Copyright (C) 2026 Lubos Dolezel

set -eu
tools=$(cd "$(dirname "$0")" && pwd)
src=$tools/../src
out=$1
mslc=$2
indium_src=$3
indium_build=$4
mkdir -p "$out"

clang-19 -std=c11 -O2 -Wall -Wextra -Werror -I"$src" \
    "$tools/msl_check.c" "$src"/MPSGraph*MSL.c -o "$out/msl_check"
"$out/msl_check" "$out" > "$out/sources.txt"
for shader in "$out"/imtocol_*.metal "$out"/coltoim_*.metal; do
    stem=${shader%.metal}
    "$mslc" -V --mask-grid-size --local-size 256 1 1 --reflect "$stem.json" -o "$stem.spv" "$shader"
    python3 - "$stem.json" "$stem.bindings" <<'PY'
import json
import sys

with open(sys.argv[1]) as file:
    entry, = json.load(file)["entry_points"]
assert entry["name"] == "mpsgraph_columns"
assert entry["local_size"] == [256, 1, 1]
assert len(entry["bindings"]) == 3
with open(sys.argv[2], "w") as file:
    print(*entry["grid_size_spec_ids"], file=file)
    for binding in entry["bindings"]:
        assert binding["kind"] == "Buffer" and binding["descriptor"]["set"] == 0
        print(binding["metal_index"], binding["descriptor"]["binding"], binding["member"], file=file)
PY
done
for file in MPSGraphMSL MPSGraphImToColMSL; do
    clang-19 -std=c11 -O2 -Wall -Wextra -Werror -I"$src" -c "$src/$file.c" -o "$out/$file.o"
done
clang++-19 -std=c++17 -O2 -Wall -Wextra -Werror -pthread -I"$src" -isystem "$indium_src/include" \
    "$tools/imtocol_host.cpp" "$out/MPSGraphMSL.o" "$out/MPSGraphImToColMSL.o" \
    -L"$indium_build" -Wl,-rpath,"$indium_build" -lindium -o "$out/imtocol_host"
"$out/imtocol_host" "$out"
