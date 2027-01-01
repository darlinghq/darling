"""Where each declaration goes: types, extensions, conformances."""
import collections, re
import tables
from model import OWN, Render, Undecided, ident

IMPORTS = ("Foundation", "CoreGraphics", "JetEngine", "JetEngineShims", "AppKit", "AVFoundation", "QuartzCore",
           "SwiftUI", "Combine", "JetUI", "JetUIShims", "AppState", "GameCenterUI", "GameCenterUIShims",
           "AppleMediaServicesUI", "AppleMediaServicesUIShims", "FeatureFlags", "PrivateShims", "ASKShims")


def marked(mark, raw, text):
    lines = text.split("\n")
    if len(lines) == 1:
        return "%s //@%s" % (text, raw)
    return "//@B %s\n%s\n//@E %s" % (raw, text, raw)


class Layout:
    def __init__(self, emitter):
        self.e = emitter
        self.model, self.d = emitter.model, emitter.decls
        self.members = {}
        for scope, members in self.d.members.items():
            for m in members.values():
                try:
                    self.members.setdefault(scope, []).append((m, marked(None, m.raw, e_text(self.e, scope, m))))
                except Undecided as x:
                    self.model.note(m.raw, str(x))

    def generics(self, path):
        n = self.model.arity[path]
        if not n:
            return ""
        outer = sum(1 for i in range(2, len(path)) if self.model.arity[path[:i]])
        return "<%s>" % ", ".join("T%d_%d" % (outer, i) for i in range(n))

    def body(self, scope):
        return [text for _, text in sorted(self.members.get(scope, []), key=lambda p: (p[0].what != "case", p[0].raw))]

    def type_block(self, path, children, indent=""):
        kind = self.model.kinds[path]
        name = ident(path[-1])
        raw = "type:" + ".".join(path[1:])
        lines = []
        if kind == "Protocol":
            bases = [Render(self.model).name(b) for b in dict.fromkeys(self.d.bases.get(path, []))]
            if tables.MEASURED.get(path) == 16 or path in tables.GUESSED_CLASS_BOUND:
                # A superclass bound would also measure 16; AnyObject is a guess where a view or controller is likely.
                bases.insert(0, "Swift.AnyObject")
            if path not in tables.MEASURED:
                self.model.note(raw, "protocol: class bound or not was not measured, guessed")
            head = "public protocol %s%s" % (name, ": " + ", ".join(bases) if bases else "")
            for aname, constraints in sorted(self.d.assoc.get(path, {}).items()):
                cons = [Render(self.model).name(c) for c in constraints]
                if not constraints:
                    self.model.note(raw, "associated type %s: constraint unknown" % aname)
                lines.append(marked(None, raw, "associatedtype %s%s" % (aname, ": " + ", ".join(cons) if cons else "")))
        elif kind == "Class":
            sup = tables.SUPERCLASS.get(path)
            if sup:
                why = "an Objective-C metaclass is imported, " if path in self.d.metaclass else ""
                self.model.note(raw, "class: %sthe superclass %s is a guess" % (why, sup))
                if any(m.what == "init" for m, _ in self.members.get((path, "", False), [])):
                    if sup == "NSViewController":
                        lines.append(marked(None, raw, 'public required init?(coder: NSCoder) { fatalError("init(coder:) has not been implemented") }'))
                    elif sup != "NSObject":
                        lines.append(marked(None, raw, 'public override init(frame frameRect: NSRect) { super.init(frame: frameRect) }'))
                        lines.append(marked(None, raw, 'public required init?(coder: NSCoder) { super.init(coder: coder) }'))
            else:
                self.model.note(raw, "class: superclass is not in the names, none declared")
            word = "open" if path in self.d.open_classes else "public"
            head = "%s class %s%s%s" % (word, name, self.generics(path), ": " + sup if sup else "")
        elif kind == "Enum":
            cases = [m for m, _ in self.members.get((path, "", False), []) if m.what == "case"]
            if cases:
                self.model.note(raw, "enum: order of cases and raw values are not in the names")
            head = "public enum %s%s" % (name, self.generics(path))
        else:
            head = "public struct %s%s" % (name, self.generics(path))
            if any(m.what == "func" and not m.static for m, _ in self.members.get((path, "", False), [])):
                self.model.note(raw, "struct: mutating methods are not told apart by the names, all declared nonmutating")
        mkey = ".".join(path[1:])
        if mkey in self.e.hand:
            self.e.used_hand.add(mkey)
            lines.append(self.e.hand[mkey])
        lines += self.body((path, "", False))
        if kind == "Structure" and self.option_set(path) and not any(
                m.what == "init" and not self.e.labels(m.node) for m, _ in self.members.get((path, "", False), [])) and "public init()" not in self.e.hand.get(mkey, ""):
            lines.append(marked(None, raw, 'public init() { notWritten("%s.init()") }' % ".".join(path[1:])))
        for c in sorted(children.get(path, [])):
            if kind == "Protocol":
                self.model.note("type:" + ".".join(c[1:]), "type nested in a protocol cannot be declared")
                continue
            lines.append(self.type_block(c, children, "\t"))
        head += self.e.type_where.get(path, "")
        return "%s { //@H %s\n%s}" % (head, raw, "".join("\t" + l.replace("\n", "\n\t") + "\n" for l in lines))

    def option_set(self, path):
        return bool({(path, ("Swift", "OptionSet")), (path, ("Swift", "SetAlgebra"))} & set(self.d.conf))

    # -- conformances

    def closure(self, proto, seen):
        if proto in seen:
            return
        seen.append(proto)
        for b in self.d.bases.get(proto, []):
            self.closure(b, seen)

    def has_cases_without_payload(self, path):
        cases = [m for m, t in self.members.get((path, "", False), []) if m.what == "case"]
        return self.model.kinds.get(path) == "Enum" and all("(" not in text.split(" //@")[0] for _, text in self.members.get((path, "", False), []) if text.startswith(("case ", "indirect case ")))

    def conformance(self, type_path, proto, raw, done):
        render = Render(self.model)
        tname = render.name(type_path)
        if proto == ("Swift", "SetAlgebra") and (type_path, ("Swift", "OptionSet")) not in self.d.conf:
            self.model.note(raw, "conformance: SetAlgebra declared through OptionSet, the names do not show which")
            proto = ("Swift", "OptionSet")
        chain = []
        self.closure(proto, chain)
        have = set()
        for scope, members in self.d.members.items():
            if scope[0] == type_path:
                for m in members.values():
                    if m.what == "init":
                        have.add("init(%s)" % ",".join(self.e.labels(m.node)))
                    else:
                        have.add(m.node[2][1][1] if m.what in ("var", "func") else m.what)
        if tables.SUPERCLASS.get(type_path) in ("NSView", "NSTextField", "NSImageView", "BackgroundView"):
            have.update(("frame", "isHidden", "hash", "=="))
        hand_members = self.e.hand.get(".".join(type_path[1:]), "")
        if "public var rawValue:" in hand_members:
            have.add("rawValue")
        if "public init(rawValue" in hand_members:
            have.add("init(rawValue)")
        lines = []
        if proto == ("Swift", "RawRepresentable") or proto == ("Swift", "OptionSet"):
            self.model.note(raw, "conformance: raw value type is taken from the member if imported, else assumed")
        for p in chain:
            if p[0] == "Swift" and p[1] in ("Equatable", "Hashable") and self.has_cases_without_payload(type_path):
                continue
            for name, text in tables.WITNESSES.get(p, []):
                if name in have or (type_path, name) in done:
                    continue
                done.add((type_path, name))
                lines.append(re.sub(r'(notWritten(?:Value)?)\("([^"]*)"', r'\1("\2 (%s)"' % raw.replace("\\", ""), text.replace("%s", tname)))
        for p in chain:
            if p == ("FeatureFlags", "FeatureFlagsKey"):
                cases = [text.split()[1] for _, text in self.members.get((type_path, "", False), []) if text.startswith("case ")]
                lines.append('public var domain: Swift.StaticString { "AppStoreKit" }')
                lines.append("public var feature: Swift.StaticString {\n\t\tswitch self {\n%s\t\t}\n\t}"
                             % "".join('\t\tcase .%s: return "%s"\n' % (c, c.strip("`")) for c in cases))
                self.model.note(raw, "conformance: domain and feature names are not in the names; ours, the case name")
            if p == ("JetEngine", "IntentModel"):
                lines.append("public typealias ReturnType = Swift.Never")
                self.model.note(raw, "conformance: associated type ReturnType is not in the names")
            if p == ("JetEngine", "Injectable"):
                lines.append("public typealias MemberObjectGraph = JetEngine.BaseObjectGraph")
                self.model.note(raw, "conformance: associated type MemberObjectGraph assumed")
            elif p == ("JetEngine", "ActionImplementation") and "perform" not in have:
                lines += ["public typealias Action = NotWrittenAction", "public typealias ObjectGraph = JetEngine.BaseObjectGraph",
                          'public func perform(_ p0: NotWrittenAction, asPartOf p1: JetEngine.BaseObjectGraph) -> JetEngine.Promise<JetEngine.ActionOutcome> { notWritten("%s.perform (%s)") }' % (tname, raw)]
                self.model.note(raw, "conformance: associated types Action and ObjectGraph are not in the names")
            elif p == ("JetUI", "EstimatedMeasurable") and "metrics" not in have and (type_path, "metrics") not in done:
                done.add((type_path, "metrics"))
                nested = type_path + ("Metrics",)
                mtype = render.name(nested) if nested in self.d.types else "Swift.Never"
                lines.append("public var metrics: %s { notWritten(\"%s.metrics\") }" % (mtype, tname))
                lines.append("public static func estimatedMeasurements(fitting p0: CGSize, using p1: %s, in p2: any JetUI.JetTraitEnvironment) -> JUMeasurements { notWritten(\"%s.estimatedMeasurements\") }" % (mtype, tname))
        head = "extension %s: %s { //@H %s" % (tname, render.name(proto), raw)
        return "%s\n%s} //@E %s" % (head, "".join("\t%s //@%s\n" % (l, raw) for l in lines), raw)

    def defaults(self):
        """For protocols that a type here conforms to: the requirements as stopped default implementations."""
        chain = []
        for (t, p) in self.d.conf:
            if p[0] == OWN:
                self.closure(p, chain)
        out = {}
        for p in chain:
            if p[0] != OWN:
                continue
            render = Render(self.model, True)
            taken = {key for scope, members in self.d.members.items() if scope[0] == p and scope[2] for key in members}
            lines = []
            for key, m in self.d.members.get((p, "", False), {}).items():
                if not ({"Tj", "Tq"} & m.flags) or key in taken:
                    continue
                try:
                    text = self.e.member((p, "", True), m)
                except Undecided:
                    continue
                lines.append(marked(None, "default:" + m.raw, text))
            if lines:
                out[p] = "extension %s {\n%s}" % (render.name(p), "".join("\t%s\n" % l for l in lines))
        return out


def e_text(emitter, scope, member):
    return emitter.member(scope, member)


def header():
    return "// Generated by generator/generate.py. Do not edit: write bodies in hand/.\n%s\n" % "".join("import %s\n" % m for m in IMPORTS)


def files(emitter, rows):
    lay = Layout(emitter)
    d, model = lay.d, lay.model
    render = Render(model)
    children = collections.defaultdict(list)
    for path in d.types:
        if path not in model.kinds:
            model.note("type:" + ".".join(path[1:]), "outer type only seen as part of a path")
            continue
        children[path[:-1]].append(path)

    blocks = collections.defaultdict(list)   # group -> [(order, text)]

    def add(group, order, text):
        blocks[group].append((order, text))

    for path in sorted(children[(OWN,)]):
        add(("own", path[1]), (0, path), lay.type_block(path, children))

    for scope in sorted(lay.members, key=repr):
        path, where, is_ext = scope
        if path == (OWN,):
            for i, text in enumerate(lay.body(scope)):
                add(("own", "Functions"), (1, i), text)
            continue
        if path[0] == OWN and not is_ext:
            continue
        head = "extension %s%s { //@H ext:%s" % (render.name(path), where, ".".join(path))
        text = "%s\n%s}" % (head, "".join("\t%s\n" % l.replace("\n", "\n\t") for l in lay.body(scope)))
        group = ("own", path[1]) if path[0] == OWN else ("ext", "%s_%s" % (path[0].strip("_"), path[1]))
        add(group, (1, where), text)

    done = set()
    for path in sorted(model.hashed):
        if path in d.types and not {(path, ("Swift", "Hashable"))} & set(d.conf) and model.kinds.get(path) != "Protocol":
            model.note("type:" + ".".join(path[1:]), "Hashable declared because it is a Set element or a Dictionary key")
            add(("own", path[1]), (2, ("Swift", "Hashable")), lay.conformance(path, ("Swift", "Hashable"), "forced:" + ".".join(path[1:]), done))
    for (tpath, proto), raw in sorted(d.conf.items()):
        group = ("own", tpath[1]) if tpath[0] == OWN else ("ext", "%s_%s" % (tpath[0].strip("_"), tpath[1]))
        add(group, (2, proto), lay.conformance(tpath, proto, raw, done))
    for p, text in sorted(lay.defaults().items()):
        add(("own", p[1]), (3, p), text)

    text = [t for group in sorted(blocks) for _, t in sorted(blocks[group], key=lambda x: repr(x[0]))]
    return {"AppStoreKit.swift": header() + "\n\n".join(text) + "\n"}
