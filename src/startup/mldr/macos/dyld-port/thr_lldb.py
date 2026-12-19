# SPDX-License-Identifier: GPL-3.0-only
# Loaded by lldb (command script import) with THR_ENTRY=hex: prints THR_OK when a thread other than the first has a frame inside the guest thread
# entry (the 0x400 bytes from that address) and the host's _pthread_start below it, else THR_FAIL.
import os
import lldb

target = lldb.debugger.GetSelectedTarget()
process = target.GetProcess()
entry = int(os.environ["THR_ENTRY"], 16)
ok = False
for i in range(1, process.GetNumThreads()):
    t = process.GetThreadAtIndex(i)
    names = [t.GetFrameAtIndex(f).GetFunctionName() or "" for f in range(t.GetNumFrames())]
    pcs = [t.GetFrameAtIndex(f).GetPC() for f in range(t.GetNumFrames())]
    entry_at = [k for k, pc in enumerate(pcs) if entry <= pc < entry + 0x400]
    start_at = [k for k, n in enumerate(names) if n == "_pthread_start"]
    print("THREAD %d frames %s" % (i, " ".join(names)))
    if entry_at and start_at and entry_at[0] < start_at[0]:
        ok = True
print("THR_OK" if ok else "THR_FAIL")
