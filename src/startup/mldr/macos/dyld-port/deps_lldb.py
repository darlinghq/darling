# SPDX-License-Identifier: GPL-3.0-only
# Loaded by lldb (command script import): prints every executable region of the attached process with the SHA-256 of its first
# 16 KiB ("RX base end sha"), and every module lldb knows ("MOD base path"). Read by deps_regions.py.
import hashlib
import lldb

target = lldb.debugger.GetSelectedTarget()
process = target.GetProcess()
regions = process.GetMemoryRegions()
info = lldb.SBMemoryRegionInfo()
for i in range(regions.GetSize()):
    regions.GetMemoryRegionAtIndex(i, info)
    if not info.IsExecutable():
        continue
    base, end, err = info.GetRegionBase(), info.GetRegionEnd(), lldb.SBError()
    data = process.ReadMemory(base, min(0x4000, end - base), err)
    print("RX %x %x %s" % (base, end, hashlib.sha256(data).hexdigest() if err.Success() else "unreadable"))
for m in target.module_iter():
    print("MOD %x %s" % (m.GetObjectFileHeaderAddress().GetLoadAddress(target), m.GetFileSpec().fullpath))
