#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""genhdr.py TEMPLATE OUT KEY=VALUE...: the configure_file step for one header, without running anything from the archive.

@KEY@ is replaced; "#cmakedefine KEY [VALUE]" becomes "#define KEY VALUE" (or "#define KEY" with no value) when KEY is set
and not 0, and "/* #undef KEY */" otherwise. Every key a template uses must be given, so a new template line fails loud.
"""
import re, sys

def main(tpl, out, pairs):
    vals = dict(p.split("=", 1) for p in pairs)
    used = set()
    def sub(m):
        k = m.group(1)
        if k not in vals:
            sys.exit("genhdr: %s: no value for @%s@" % (tpl, k))
        used.add(k)
        return vals[k]
    lines = []
    for line in open(tpl, encoding="utf-8").read().split("\n"):
        m = re.match(r"#cmakedefine\s+(\w+)(?:\s+(.*))?$", line)
        if m:
            k, rest = m.group(1), (m.group(2) or "").strip()
            if k not in vals:
                sys.exit("genhdr: %s: no value for #cmakedefine %s" % (tpl, k))
            used.add(k)
            if vals[k] in ("", "0"):
                line = "/* #undef %s */" % k
            else:
                line = ("#define %s %s" % (k, re.sub(r"@(\w+)@", sub, rest))).rstrip()
        elif '"@VAR@"' not in line:  # tiffconf.h.cmake.in names the syntax in a comment
            line = re.sub(r"@(\w+)@", sub, line)
        lines.append(line)
    unused = set(vals) - used
    if unused:
        sys.exit("genhdr: %s: unused keys %s" % (tpl, sorted(unused)))
    with open(out, "w", encoding="utf-8") as fh:
        fh.write("\n".join(lines))

if __name__ == "__main__":
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    main(sys.argv[1], sys.argv[2], sys.argv[3:])
