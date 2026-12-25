#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Mutation test of coverage.py: each mutant is a copy of the script with one rule broken, and
test_coverage.py must fail on it, naming the tests that catch it."""
import os
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))

# (what is broken, text in coverage.py, replacement, a test that must fail)
MUTANTS = [
    ('qd as code counted', 'if imp.cls == 1 and imp.symbol in DATA_BRIDGES}', 'if imp.symbol in DATA_BRIDGES}', 'test_the_port_wrappers_go_with_an_application_that_imports_qd'),
    ('sample names repeated across --imports accepted', 'if again:', 'if False:', 'test_bad_inputs_fail_loudly'),
    ('port wrappers for every application', 'if uses_qd and name in PORT_WRAPPERS:', 'if name in PORT_WRAPPERS:', 'test_bridges'),
    ('qd not noticed per application', 'qd_files = {imp.file for imp in imports if imp.cls == 1 and imp.symbol in DATA_BRIDGES}', 'qd_files = set()', 'test_the_port_wrappers_go_with_an_application_that_imports_qd'),
    ('other identifiers counted as true only', 'results = {evaluate("0"), evaluate("1")}', 'results = {evaluate("1")}', 'test_thirty_two_bit_view_of_the_conditions'),
    ('elif verdict not recorded', 'top[1], here, top[2] = True, v, v', 'top[1], here, top[2] = True, v, False', 'test_thirty_two_bit_view_of_the_conditions'),
    ('output file opened before the table is built', 'names = emit_upp_names(index)\n            with open(a.emit_upp_names, "w") as fh:\n                fh.write(names)', 'with open(a.emit_upp_names, "w") as fh:\n                fh.write(emit_upp_names(index))', 'test_bad_inputs_fail_loudly'),
    ('report cuts by framework before ranking', 'ranked = sorted(missing.items(), key=lambda kv: (-len(kv[1]), kv[0][0], kv[0][1]))', 'ranked = sorted(missing.items(), key=lambda kv: (kv[0][0], -len(kv[1]), kv[0][1]))', 'test_the_report_ranks_by_the_number_of_samples_before_it_cuts'),
    ('weak present list dropped', 'imp.weak and r.kind in (PRESENT_PPC, BRIDGE)', 'False', 'test_report'),
    ('libraries without a group not listed', 'NO_LIBRARY in (r.kind, r.inner)', 'False', 'test_report'),
    ('empty header index accepted', 'if not index.decls:', 'if False:', 'test_bad_inputs_fail_loudly'),
    ('empty UPP table accepted', 'if not index.upp_names():', 'if False:', 'test_emit_upp_names'),
    ('errors of the inputs not reported', 'except (OSError, ValueError) as e:', 'except KeyError as e:', 'test_bad_inputs_fail_loudly'),
    ('--top accepts anything', 'type=positive', 'type=int', 'test_bad_inputs_fail_loudly'),
    ('group image missing from the manifest accepted', 'if ident not in images:', 'if False:', 'test_group_images_must_be_in_the_manifest'),
    ('one ppc image among the definitions is not enough', 'if any(self.images[i].ppc_slice for i in defs):', 'if all(self.images[i].ppc_slice for i in defs):', 'test_presence_prefers_a_ppc_slice'),
    ('outside images taken alphabetically', 'return (OUTSIDE_GROUP, ppc) if ppc else (I386_ONLY, outside)', 'return (OUTSIDE_GROUP if self.images[outside[0]].ppc_slice else I386_ONLY), outside', 'test_presence_prefers_a_ppc_slice'),
    ('class check by substring', 'row[7] not in ("0", "1", "2", "3", "4")', 'row[7] not in "01234"', 'test_import_reader'),
    ('symbolic links not followed', 'os.walk(root, followlinks=True)', 'os.walk(root)', 'test_scan_tree_follows_links_and_stops_at_loops'),
    ('links to ancestors entered', 'dirs[:] = sorted(d for d in dirs if not (here + os.sep).startswith(os.path.realpath(os.path.join(dirpath, d)) + os.sep))', 'dirs[:] = sorted(dirs)', 'test_scan_tree_follows_links_and_stops_at_loops'),
    ('missing header root accepted', 'if not os.path.isdir(root):', 'if False:', 'test_scan_tree_follows_links_and_stops_at_loops'),
    ('attribute macros taken for names', 'if before and not ATTRIBUTE.fullmatch(it[1]):', 'if before:', 'test_attribute_macros_and_functions_that_return_function_pointers'),
    ('functions returning function pointers missed', 'if it[2][:1] == ["*"]:  # void', 'if False:  # void', 'test_attribute_macros_and_functions_that_return_function_pointers'),
    ('pointer to pointer to function flagged', 'and p[k + 2:k + 3] != ["*"]', '', 'test_attribute_macros_and_functions_that_return_function_pointers'),
    ('bounds macro taken for a function pointer', 'and not BOUNDS.fullmatch(p[k - 1])', '', 'test_attribute_macros_and_functions_that_return_function_pointers'),
    ('private protocol headers in the callback table', 'if index.decls[name].owners <= PRIVATE_HEADER_OWNERS:', 'if False:', 'test_private_protocol_headers_are_not_an_import_library'),
    ('indirect marker not checked', 'parts[2] == "(indirect"', 'True', 'test_nm'),
    ('indirect line length not checked', 'len(parts) >= 4 and parts[0] == "I"', 'parts[0] == "I"', 'test_nm'),
    ('empty deps file raises IndexError', 'if not deps or image_id', 'if image_id', 'test_manifest_and_reach'),
    ('manifest line numbers start at 0', 'enumerate(fh, 1)', 'enumerate(fh, 0)', 'test_manifest_and_reach'),
    ('manifest comments not skipped', 'if not line.strip() or line.startswith("#"):', 'if not line.strip():', 'test_manifest_and_reach'),
    ('unlisted dependencies not shown', 'gone = missing_deps(cov.images, used)', 'gone = []', 'test_report'),
    ('reach set without a cycle guard', 'if cur in seen or cur not in images:', 'if cur not in images:', 'test_manifest_and_reach'),
    ('fat nm text accepted', 'if "(for architecture" in text:', 'if False:', 'test_nm'),
    ('first line of a deps file not checked', 'if not deps or image_id(deps[0]) != f[0]:', 'if False:', 'test_manifest_and_reach'),
    ('duplicate manifest id accepted', 'if f[0] in images:', 'if False:', 'test_manifest_and_reach'),
    ('unlisted dependencies not reported', 'out.update(d for d in images[i].deps if d not in images)', 'pass', 'test_manifest_and_reach'),
    ('non-hex first field accepted', 're.fullmatch(r"[0-9a-fA-F]+", parts[0])', 'True', 'test_nm'),
    ('kind that is not a letter accepted', 'not kind.isalpha() or ', '', 'test_nm'),
    ('empty name accepted', '        if name:\n            syms[name]', '        if True:\n            syms[name]', 'test_nm'),
    ('deps regex not anchored', 'r"^\\s+(\\S+) \\("', 'r"(\\S+) \\("', 'test_deps'),
    ('indirect symbols (re-exports) ignored', 'parts[0] == "I" and parts[2] == "(indirect"', 'False', 'test_nm'),
    ("reach set without dependencies", "stack.extend(images[cur].deps)", "pass", "test_manifest_and_reach"),
    ("reach set follows dependents", "stack.extend(images[cur].deps)",
     "stack.extend(i for i, im in images.items() if cur in im.deps)", "test_reach_follows_dependencies_only_as_far_as_they_go"),
    ("undefined symbols counted as exports", 'kind in "Uu"', 'kind in ""', "test_nm"),
    ("__LP64__ blocks kept", "active = active and v is not False", "active = active",
     "test_thirty_two_bit_view_of_the_conditions"),
    ("elif after a taken branch kept", "if top[1] and top[2]:", "if False:", "test_thirty_two_bit_view_of_the_conditions"),
    ("else after a taken branch kept", "active = top[0] and not (top[1] and top[2])", "active = top[0]",
     "test_thirty_two_bit_view_of_the_conditions"),
    ("#if 0 kept", 'if cond.strip() == "0":', "if False:", "test_thirty_two_bit_view_of_the_conditions"),
    ("function bodies not skipped", 'if "(" in head and re.search', 'if False and "(" in head and re.search',
     "test_chunks"),
    ("UPP typedef parameters flagged as callbacks", 'return [(i, t) for i, t in d.callbacks if t == "raw" or not t.endswith("UPP")]',
     "return list(d.callbacks)", "test_upp_typedef_parameters_are_left_to_the_upp_bridge"),
    ("raw function pointer parameters not flagged", 'found.append((i, "raw"))', "pass",
     "test_raw_function_pointer_parameters_are_flagged"),
    ("typedef chains not followed", "name = self.aliases.get(name)", "name = None",
     "test_typedef_chains_resolve_to_a_function_pointer"),
    ("pointer to a function pointer typedef flagged", '            if "*" in p:\n                continue\n', "",
     "test_pointer_to_a_function_pointer_typedef_and_plain_parameters_are_not_flagged"),
    ("macro-only New<X>UPP not indexed", 'self.add(m, "macro", owner)', "pass", "test_declared_upp_names_include_macros"),
    ('weak rule dropped', 'if imp.weak and res.kind not in (PRESENT_PPC, BRIDGE):', 'if False and res.kind not in (PRESENT_PPC, BRIDGE):',
     'test_weak_imports_are_tolerated_unless_they_are_present'),
    ('weak present import hidden', 'if imp.weak and res.kind not in (PRESENT_PPC, BRIDGE):', 'if imp.weak:',
     'test_weak_imports_are_tolerated_unless_they_are_present'),
    ('UPP bridge off', '            return BRIDGE_UPP\n', '            return None\n',
     'test_bridges'),
    ('port wrappers not bridged', 'if uses_qd and name in PORT_WRAPPERS:', 'if False:',
     'test_bridges'),
    ('qd bridged whatever the class', 'if imp.cls == 1 and name in DATA_BRIDGES:', 'if name in DATA_BRIDGES:',
     'test_bridges'),
    ('callback adapters not needed', 'res = Result(kind)\n                if self.unadapted(imp):', 'res = Result(kind)\n                if False:',
     'test_a_present_function_that_takes_a_raw_callback_needs_the_adapter'),
    ('adapted parameter still needs the adapter', 'for i, t in self.index.callback_params(imp.symbol) if i != done]',
     'for i, t in self.index.callback_params(imp.symbol)]', 'test_an_adapted_parameter_counts_as_covered'),
    ('an adapter covers every library', 'done = self.adapters.get((imp.library, imp.symbol))', 'done = next((p for (l, n), p in self.adapters.items() if n == imp.symbol), None)',
     'test_an_adapter_covers_its_own_library_and_parameter_only'),
    ('an adapter covers every parameter', 'if i != done]', 'if done is None]', 'test_an_adapter_does_not_cover_the_other_callback_of_a_function'),
    ('i386-only functions skip the adapter need', 'res = Result("%s(%s)" % (kind, defs[0]), [("F" if kind == I386_ONLY else "map", defs[0])])\n                if self.unadapted(imp):',
     'res = Result("%s(%s)" % (kind, defs[0]), [("F" if kind == I386_ONLY else "map", defs[0])])\n                if False:',
     'test_an_adapter_does_not_make_an_i386_only_image_ready'),
    ('New<X>UPP functions in the callback table', 'or NEW_UPP.match(name) or', 'or', 
     'test_the_new_upp_functions_are_left_to_their_bridge'),
    ('the launcher\'s own headers in the callback table', 'or index.decls[name].owners <= {"LaunchCFMApp"}:', ':',
     'test_the_launchers_own_headers_are_not_an_import_library'),
    ('callback table not sorted', 'for name in sorted(index.decls):\n        params', 'for name in list(index.decls):\n        params',
     'test_the_rows_are_in_byte_order_for_the_search_in_c'),
    ('callback mask is the index', 'sum(1 << i for i in params)', 'sum(params)', 'test_every_callback_parameter_of_a_function_is_one_bit'),
    ('callback parameter 32 accepted', 'if params[-1] > 31:', 'if params[-1] > 99:', 'test_every_callback_parameter_of_a_function_is_one_bit'),
    ('empty callback table accepted', 'if not rows:\n        raise ValueError("no function with', 'if False:\n        raise ValueError("no function with',
     'test_no_callback_at_all_is_an_error'),
    ('duplicate adapter rows accepted', 'if key in rows:', 'if False:', 'test_load_adapters'),
    ('empty adapter file accepted', 'if not rows:\n        raise ValueError("cfm_adapters.inc has no', 'if False:\n        raise ValueError("cfm_adapters.inc has no',
     'test_load_adapters'),
    ('header file roots refused', 'if os.path.isfile(root) and root.endswith(".h"):', 'if False:', 'test_a_header_file_is_a_root'),
    ('ambiguity not recorded', 'if len(defs) > 1:', 'if len(defs) > 9:',
     'test_a_symbol_reached_through_two_images_is_listed_as_ambiguous'),
    ('missing library is not fatal', 'FATAL = (NOT_DECLARED, NO_LIBRARY)', 'FATAL = (NOT_DECLARED,)',
     'test_verdicts'),
    ('symbols outside the group not found', 'outside = sorted(i for i, im in self.images.items() if name in im.exports)', 'outside = []',
     'test_statuses'),
    ('i386-only image without ppc slice counts as ppc', 'if any(self.images[i].ppc_slice for i in defs):', 'if defs:',
     'test_statuses'),
    ('verdict column dropped', '+ [verdict(res)]))', '+ ["?"]))',
     'test_report'),
]


def main():
    src = open(os.path.join(HERE, "coverage.py")).read()
    bad = 0
    for what, old, new, must_fail in MUTANTS:
        if src.count(old) != 1:
            print("FAIL mutant %r: the text to replace occurs %d times" % (what, src.count(old)))
            bad += 1
            continue
        with tempfile.TemporaryDirectory() as d:
            path = os.path.join(d, "coverage.py")
            with open(path, "w") as fh:
                fh.write(src.replace(old, new))
            env = dict(os.environ, COVERAGE_PY=path)
            try:
                r = subprocess.run([sys.executable, "-I", os.path.join(HERE, "test_coverage.py")], env=env,
                                   capture_output=True, text=True, timeout=10)
            except subprocess.TimeoutExpired:  # a mutant that hangs is caught as well
                print("ok   mutant %r hangs the tests" % what)
                continue
        if r.returncode == 0 or ("FAIL: " + must_fail) not in r.stderr and ("ERROR: " + must_fail) not in r.stderr:
            print("FAIL mutant %r survived or was caught by the wrong test (want %s)" % (what, must_fail))
            bad += 1
        else:
            print("ok   mutant %r is caught by %s" % (what, must_fail))
    return 1 if bad else 0


sys.exit(main())
