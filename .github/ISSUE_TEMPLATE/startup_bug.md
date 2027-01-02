---
name: Startup Bug
about: An issue with Darling's startup
labels: 'bug, container'
---

**Expected Result**
What did you expect to happen?

**Actual Result**
What did happen?

**Steps To Reproduce**
1. If possible, what steps can you take to reproduce the issue?

**```strace``` Output**
Run ```sudo strace -f -u $USER darling shell```, what is the output?
```
Put the command output here!
```

**```darling status``` Output**
Run ```darling status --json```
```
Put the command output here!
```

**```dserver.log```**
Put the end of ```~/.darling/private/var/log/dserver.log``` here (or of the same file in your ```DPREFIX```), if it exists.
```
Put the log here!
```

**```dmesg``` Output**
Run ```dmesg | grep overlay```
```
Put the command output here!
```

**System Information**
What system are you running?

| Software | Version |
| --- | --- |
| Linux Kernel | X.Y.Z |
| Distro | Distro X.Y |
| Architecture | x86_64 or aarch64 |
| Darling | Nightly build name or Git Commit Hash |
