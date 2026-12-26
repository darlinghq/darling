# SPDX-License-Identifier: GPL-3.0-only
# Usage: python3 -I check_api.py [darlinghost.h]. Allowlist for what the bridge can marshal (hostlib-bridge R5 does not exist yet).
import re, sys, os
path = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'include', 'darlinghost.h')
src = re.sub(r'/\*.*?\*/|//[^\n]*', '', open(path).read(), flags=re.S)
src = re.sub(r'(?m)^[ \t]*#.*(\\\n.*)*$', '', src)  # preprocessor lines, with continuations
src = re.sub(r'extern\s+"C"\s*\{', '', src)
src = re.sub(r'(?m)^\}\s*$', '', src)  # the extern "C" close
bad, fields, ints = [], r'u?int32_t\s+\w+(\[\w+\])?(\s*,\s*\w+(\[\w+\])?)*', ('uint32_t', 'int32_t')
def struct_body(m):
	for f in m.group(2).split(';'):
		if f.strip() and not re.fullmatch(fields, ' '.join(f.split())): bad.append('struct field: ' + ' '.join(f.split()))
	return 'struct ' + m.group(1)
src = re.sub(r'struct\s+(\w*)\s*\{([^{}]*)\}', struct_body, src)
src = re.sub(r'\)\s*\{[^{}]*\}', ') @B;', src)  # inline helper bodies, marked as stripped
stmts = [' '.join(s.split()) for s in src.split(';') if s.strip()]
structs = {m.group(1) for s in stmts for m in [re.fullmatch(r'typedef struct \w+ (\w+)', s)] if m}
for s in stmts:
	if s.startswith('DH_STATIC_ASSERT') or re.fullmatch(r'typedef struct \w+ \w+', s): continue
	m = re.fullmatch(r'(static inline )?(\w+)\s+(\w+)\s*\((.*)\)( @B)?', s)
	if not m or '...' in s or '[' in m.group(4) or re.search(r'\(', m.group(4)): bad.append('not allowed: ' + s); continue
	params = [p.strip() for p in m.group(4).split(',') if p.strip() not in ('', 'void')]
	if len(params) > 8: bad.append('%s: %d parameters' % (m.group(3), len(params)))
	if m.group(5) and not m.group(1): bad.append('definition with a body: ' + s)
	if m.group(1) and m.group(5): continue  # inline helpers with a body are not exported, so they may use 64-bit values
	if m.group(2) not in ints + ('void',): bad.append('return type: ' + s)
	for p in params:
		t = [w for w in p.replace('*', ' * ').split() if w != 'const']
		if '*' not in t: ok = t[0] in ints and len(t) == 2
		else: ok = t[0] in ints + ('void', 'char') + tuple(structs)
		if p.count('*') > 1: ok = False
		if not ok: bad.append('%s: parameter: %s' % (m.group(3), p))
for b in bad: print('check_api: %s: %s' % (path, b))
sys.exit(1 if bad else 0)
