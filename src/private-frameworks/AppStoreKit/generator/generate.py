"""generate.py --names names.txt --hand <dir> --demangler <swift-demangle> --out <dir>

Writes <out>/AppStoreKit.swift, the declarations of every Swift name in names.txt, and <out>/UNDECIDED.tsv, what the
names do not say and was chosen here. A body is written in any <hand>/*.swift as
    // body: <raw name of the member; the one after //@ in the generated file>
    <statements>
    // end
and takes the place of the stopped body. A run fails if a block matches no declaration. A body that is empty or only
returns nil, false, zero or an empty value logs once that it is a stub, unless it starts with a "// complete:" line.
"""
import argparse, collections, os, re
import demangle, layout, tables
from model import *

class Decls:
    """Everything that will be written, keyed by where it goes."""

    def __init__(self, model, rows):
        self.model = model
        self.members = collections.OrderedDict()  # scope key -> {member key: Member}
        self.conf = collections.OrderedDict()     # (type path, protocol path) -> raw
        self.bases = collections.defaultdict(list)
        self.assoc = collections.defaultdict(dict)  # protocol path -> {name: [constraint]}
        self.open_classes = set()
        self.metaclass = set()  # classes whose Objective-C metaclass is imported
        self.types = set()
        for raw, tree in rows:
            for p in (path_of(n) for n in walk(tree) if n[0] in NOMINAL):
                if p[0] == OWN:
                    self.types.update(p[:i] for i in range(2, len(p) + 1))
            try:
                self.add(raw, tree)
            except Undecided as e:
                model.note(raw, str(e))

    def scope(self, ctx):
        """(type path, constraint clause, is extension)"""
        if ctx[0] == "Extension":
            sig = child(ctx, "DependentGenericSignature")
            path = path_of(ctx[2][1])
            names = tables.FOREIGN_PARAMS.get(path)
            where = Render(self.model, self.model.kinds.get(path) == "Protocol", names).where(sig) if sig else ""
            return path, where, True
        if ctx[0] == "Module":
            return (ctx[1],), "", False
        return path_of(ctx), "", False

    def add(self, raw, tree):
        what, ctx, node, static, flags = classify(tree)
        if what == "conformance":
            pc = ctx
            self.conf.setdefault((path_of(pc[2][0]), path_of(pc[2][1])), raw)
            return
        if what == "BaseConformanceDescriptor":
            self.bases[path_of(node[2][0])].append(path_of(node[2][1]))
            return
        if what == "AssociatedTypeDescriptor":
            ref = node[2][0]
            self.assoc[path_of(child(ref, "Type"))].setdefault(child(ref, "Identifier")[1], [])
            return
        if what == "AssociatedConformanceDescriptor":
            ref = node[2][1][2][0]
            names = self.assoc[path_of(node[2][0])].setdefault(child(ref, "Identifier")[1], [])
            names.append(path_of(node[2][2]))
            return
        if what == "MethodLookupFunction":
            self.open_classes.add(path_of(ctx))
            return
        if what in ("OpaqueTypeDescriptor", "TypeMetadataAccessFunction", "NominalTypeDescriptor", "ProtocolDescriptor",
                    "Metaclass", "Destructor", "TypeMetadata"):
            return
        if what == "TypeMangling":
            raise Undecided("the demangler reads this as a bare type, so the member cannot be rebuilt")
        if what == "unhandled":
            raise Undecided("global node %s not handled" % node[0])
        path, where, is_ext = self.scope(ctx)
        if what == "init" or what == "case":
            key_node = node[2][1:]
        else:
            key_node = node[2][1:]
        key = (what, static, repr(key_node))
        scope = (path, where, is_ext and (path[0] != OWN or where != "" or self.model.kinds.get(path) == "Protocol"))
        m = self.members.setdefault(scope, collections.OrderedDict()).setdefault(key, Member(what, node, static))
        m.flags |= flags
        role = "".join(sorted(flags)) or "direct"
        m.raws[role] = raw
        if self.model.kinds.get(path) == "Class" and not scope[2] and ("Tq" in flags or "fc" in flags):
            self.open_classes.add(path)


# ---------------------------------------------------------------- emitting

def logged(body, label):
    """A hand body that does nothing or only answers "nothing" also logs that it is a stub."""
    if body.lstrip().startswith("// complete:"):
        return body
    lines = body.splitlines()
    notes = [l for l in lines if not l.strip() or l.strip().startswith("//")]
    code = " ".join(l.strip() for l in lines if l not in notes)
    answer = re.fullmatch(r'(return )?(nil|false|0|0\.0|\[\]|\[:\]|"")', code)
    if code and not answer:
        return body
    return "\n".join(notes + ['\tlogStub("%s")' % label] + (["\treturn %s" % answer[2]] if answer else []))


class Emitter:
    def __init__(self, model, decls, hand):
        self.model, self.decls, self.hand, self.used_hand = model, decls, hand, set()
        self.type_where = {}

    def body(self, raw, label, value=None, kind=None):
        key = (kind + ":" + raw) if kind and (kind + ":" + raw) in self.hand else raw
        if key in self.hand:
            self.used_hand.add(key)
            text = self.hand[key]
            text = logged(text, label)
            return "{\n%s\n}" % text
        if value:
            return '{ return notWrittenValue("%s (%s)") as %s }' % (label, raw, value)
        return '{ notWritten("%s (%s)") }' % (label, raw)

    def label(self, path, name):
        return ".".join((path[1:] if path[0] == OWN else path) + (name,))

    def context_depth(self, path):
        return 1 if self.model.arity[path] or self.model.kinds.get(path) == "Protocol" else 0

    def member(self, scope, m):
        """One declaration, as text ending in its marker."""
        path, where, is_ext = scope
        kind = self.model.kinds.get(path, "Module")
        in_protocol = kind == "Protocol" and not is_ext
        r = Render(self.model, kind == "Protocol", tables.FOREIGN_PARAMS.get(path) if is_ext else None)
        if in_protocol and not ({"Tj", "Tq"} & m.flags):
            raise Undecided("protocol member without requirement descriptor or thunk")
        dispatched = bool({"Tj", "Tq"} & m.flags)
        prefix = ""
        if not in_protocol:
            prefix = "public "
            if kind == "Class" and not is_ext and path[0] == OWN:
                if "Tq" in m.flags:
                    prefix = "open " if path in self.decls.open_classes and m.what != "init" else "public "
                elif not dispatched and m.what != "init":
                    prefix = "public final " if not m.static else "public "
        static = ""
        if m.static:
            static = "class " if kind == "Class" and dispatched and not is_ext else "static "
        depth = self.context_depth(path)
        node = m.node
        if m.what == "var":
            name, tnode = node[2][1][1], node[2][-1]
            t = r.type(tnode)
            settable = bool({"set", "modify"} & m.flags)
            opaque = unwrap(tnode)[0] == "OpaqueReturnType"
            if opaque:
                proto, value = tables.opaque(path, name)
                self.model.note(m.raw, "opaque result: the protocol is not in the name, %s assumed" % proto)
                return "%s%svar %s: some %s %s" % (prefix, static, ident(name), proto,
                                                   self.body(m.raw, self.label(path, name), value))
            if in_protocol:
                return "%svar %s: %s { get%s }" % (static, ident(name), t, " set" if settable else "")
            if not m.static and name in tables.OVERRIDES.get(path, ()):
                prefix = "public final override " if "final " in prefix else "public override "
            label = self.label(path, name)
            get = self.raw_for(m, "get")
            text = "get %s" % self.body(get, label, kind="get")
            if settable:
                text += " set %s" % self.body(self.raw_for(m, "set"), label + ".set", kind="set")
            return "%s%svar %s: %s { %s }" % (prefix, static, ident(name), t, text)
        if m.what == "subscript":
            labels = self.labels(node)
            gen, wh, fn = r.signature(child(node, "Type"), depth)
            params = []
            for i, (_, t, v) in enumerate(r.args(fn)):
                lab = labels[i] if i < len(labels) else "_"
                params.append(("" if lab == "_" else lab + " ") + "p%d: %s" % (i, r.parameter(t, v)))
            ret = r.type(child(fn, "ReturnType")[2][0])
            head = "%s%ssubscript%s(%s) -> %s%s" % (prefix, static, gen, ", ".join(params), ret, wh)
            settable = bool({"set", "modify"} & m.flags)
            if in_protocol:
                return head + " { get%s }" % (" set" if settable else "")
            label = self.label(path, "subscript")
            text = "get %s" % self.body(self.raw_for(m, "get"), label)
            if settable:
                text += " set %s" % self.body(self.raw_for(m, "set"), label + ".set")
            return "%s { %s }" % (head, text)
        if m.what == "case":
            name = node[2][1][1]
            _, wh, fn = r.signature(child(node, "Type"), depth)
            if wh:
                owner = next((path[:i] for i in range(2, len(path) + 1) if self.model.arity[path[:i]]), path)
                self.type_where[owner] = wh
            result = unwrap(child(fn, "ReturnType")[2][0])
            if result[0] == "FunctionType":
                elems = []
                args = r.args(result)
                single = len(args) == 1 and unwrap(child(result, "ArgumentTuple")[2][0])[0] == "Tuple"
                if single:
                    self.model.note(m.raw, "enum case: its one payload is labelled and the label is not in the name, 'value' assumed")
                for lab, t, _ in args:
                    elems.append(("%s: " % ident(lab[1]) if lab else "value: " if single else "") + r.type(t))
                recursive = any(re.search(r"\b%s\b(?!\.)" % re.escape(r.name(path)), e) for e in elems)
                return "%scase %s(%s)" % ("indirect " if recursive else "", ident(name), ", ".join(elems))
            return "case %s" % ident(name)
        labels = self.labels(node)
        gen, wh, fn = r.signature(child(node, "Type"), depth)
        params, names = [], []
        for i, (tl, t, v) in enumerate(r.args(fn)):
            lab = labels[i] if i < len(labels) else "_"
            names.append(lab)
            params.append("%s p%d: %s" % (ident(lab) if lab != "_" else "_", i, r.parameter(t, v)))
        sig = ", ".join(params)
        if m.what == "init":
            ret = unwrap(child(fn, "ReturnType")[2][0])
            failable = "?" if ret[0] == "BoundGenericEnum" and path_of(ret) == ("Swift", "Optional") and path != ("Swift", "Optional") else ""
            word = ""
            if kind == "Class" and not in_protocol:
                if is_ext:
                    word = "convenience "
                elif path[0] != OWN:
                    word = ""
                elif dispatched:
                    word = "required "
            head = "%s%sinit%s%s(%s)%s%s" % (prefix, word, failable, gen, sig, r.effects(fn), wh)
            if in_protocol:
                return head
            raw = self.raw_for(m, "fC")
            return "%s %s" % (head, self.body(raw, self.label(path, "init")))
        fname = node[2][1]
        op = fname[0] in ("InfixOperator", "PrefixOperator", "PostfixOperator")
        name = fname[1] if op else ident(fname[1])
        if op:
            params = ["p%d: %s" % (i, r.parameter(t, v)) for i, (_, t, v) in enumerate(r.args(fn))]
            sig = ", ".join(params)
            if fname[0] != "InfixOperator":
                static += fname[0][:-8].lower() + " "
        ret_node = child(fn, "ReturnType")[2][0]
        opaque = unwrap(ret_node)[0] == "OpaqueReturnType"
        value = None
        if opaque:
            proto, value = tables.opaque(path, fname[1])
            self.model.note(m.raw, "opaque result: the protocol is not in the name, %s assumed" % proto)
            ret = "some " + proto
        else:
            ret = r.type(ret_node)
        arrow = "" if ret == "()" else " -> " + ret
        space = " " if op else ""
        head = "%s%sfunc %s%s%s(%s)%s%s%s" % (prefix, static, name, space, gen, sig, r.effects(fn), arrow, wh)
        if in_protocol:
            return head
        return "%s %s" % (head, self.body(self.raw_for(m, "direct"), self.label(path, fname[1]), value))

    def raw_for(self, m, role):
        if role in m.raws:
            return m.raws[role]
        if role == "direct":
            return m.raws.get("Tu", m.raw)
        for k, v in sorted(m.raws.items()):
            if role in k and "Tj" not in k and "Tq" not in k:
                return v
        return m.raw

    def labels(self, node):
        ll = child(node, "LabelList")
        return [c[1] if c[0] == "Identifier" else "_" for c in ll[2]] if ll else []


def load_hand(directory):
    """Blocks '// body|members|get|set: <key>' ... '// end'."""
    hand = {}
    for f in sorted(os.listdir(directory)):
        if not f.endswith(".swift"):
            continue
        text = open(os.path.join(directory, f)).read()
        for kind, key, body in re.findall(r"^// (body|members|get|set): (\S+)\n(.*?)^// end$", text, re.M | re.S):
            hkey = (kind + ":" + key) if kind in ("get", "set") else key
            if hkey in hand:
                raise SystemExit("hand: %s written twice" % hkey)
            hand[hkey] = body.rstrip("\n")
    return hand


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    for option in ("--names", "--hand", "--demangler", "--out"):
        parser.add_argument(option, required=True)
    args = parser.parse_args()
    with open(args.names) as f:
        names = [line.split("\t")[0] for line in f.read().splitlines() if line and not line.startswith("#")]
    rows = demangle.trees([n for n in names if n.startswith("_$s")], args.demangler)
    model = Model(rows)
    decls = Decls(model, rows)
    for n in (n for n in names if not n.startswith("_$s")):
        meta = re.match(r"_OBJC_METACLASS_\$__TtC11AppStoreKit\d+(\w+)$", n)
        if meta:
            decls.metaclass.add((OWN, meta[1]))
            decls.open_classes.add((OWN, meta[1]))
        else:
            model.note(n, "C or Objective-C name: not a Swift declaration, written by hand")
    hand = load_hand(args.hand)
    emitter = Emitter(model, decls, hand)
    model.note("*", "default arguments: no imported name shows one, none declared")
    model.note("*", "public or open, final or not: only what thunks and descriptors show; a member without them is final")
    model.note("*", "stored layout, frozen or not, class bound generics: nothing is declared that the names do not show")
    files = layout.files(emitter, rows)
    stale = [k for k in hand if k not in emitter.used_hand]
    if stale:
        raise SystemExit("hand blocks without a declaration: " + " ".join(stale))
    files["UNDECIDED.tsv"] = "".join("%s\t%s\n" % u for u in sorted(model.undecided))
    os.makedirs(args.out, exist_ok=True)
    for name, text in files.items():
        with open(os.path.join(args.out, name), "w") as f:
            f.write(text)
    print("AppStoreKit: %d names, %d Swift declarations read, %d undecided rows" % (len(names), len(rows), len(model.undecided)))


if __name__ == "__main__":
    main()
