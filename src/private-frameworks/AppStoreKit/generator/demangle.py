"""The node tree of swift-demangle -expand, for a list of raw names. A node is (kind, text, children)."""
import re, subprocess

LINE = re.compile(r'kind=(\w+)(?:, text="(.*)"|, index=(\d+))?')


def trees(names, tool):
    out = subprocess.run([tool, "-expand"], input="".join(n + "\n" for n in names),
                         capture_output=True, text=True, check=True, timeout=120).stdout
    res, stack = [], []
    for line in out.splitlines():
        if line.startswith("Demangling for "):
            res.append([line[15:], None])
            stack = []
            continue
        body = line.lstrip(" ")
        if not body.startswith("kind="):
            continue
        depth = (len(line) - len(body)) // 2
        m = LINE.match(body)
        node = (m[1], m[2] if m[2] is not None else m[3], [])
        del stack[depth:]
        if stack:
            stack[-1][2].append(node)
        else:
            res[-1][1] = node
        stack.append(node)
    if [r[0] for r in res] != names or any(r[1] is None for r in res):
        raise SystemExit("demangler did not return a tree for every name")
    return res
