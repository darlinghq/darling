"""What the imported names say: the demangler's trees, the kinds of types, and the Swift spelling of a type."""
import collections, re
import tables

OWN = "AppStoreKit"
NOMINAL = ("Structure", "Class", "Enum", "Protocol", "TypeAlias")
KEYWORDS = set("associatedtype class deinit enum extension fileprivate func import init inout internal let open operator private "
               "protocol public rethrows static struct subscript typealias var break case continue default defer do else "
               "fallthrough for guard if in repeat return switch where while as Any catch false is nil super self Self throw throws "
               "true try".split())


def ident(s):
    return "`%s`" % s if s in KEYWORDS else s


def child(node, kind):
    return next((c for c in node[2] if c[0] == kind), None)


def unwrap(node):
    while node[0] == "Type":
        node = node[2][0]
    return node


def path_of(node):
    """(module, names...) of a nominal node, through extension contexts."""
    node = unwrap(node)
    if node[0].startswith("BoundGeneric"):
        node = unwrap(node[2][0])
    if node[0] == "Extension":
        return path_of(node[2][1])
    if node[0] == "Module":
        return (node[1],)
    return path_of(node[2][0]) + (node[2][1][1],)


def walk(node):
    yield node
    for c in node[2]:
        yield from walk(c)


class Undecided(Exception):
    pass


# ---------------------------------------------------------------- members

class Member:
    def __init__(self, what, node, static):
        self.what, self.node, self.static = what, node, static
        self.flags = set()
        self.raws = {}        # accessor or role -> raw name

    @property
    def raw(self):
        return sorted(self.raws.items())[0][1]


def classify(tree):
    """(what, context node, member node or None, static, role flags) of one global."""
    flags, static = set(), False
    kids = tree[2]
    if kids[0][0] == "AsyncFunctionPointer":
        flags.add("Tu")
        kids = kids[1:]
    node = kids[0]
    while True:
        k = node[0]
        if k == "Static":
            static, node = True, node[2][0]
        elif k in ("DispatchThunk", "MethodDescriptor", "PropertyDescriptor"):
            flags.add({"DispatchThunk": "Tj", "MethodDescriptor": "Tq", "PropertyDescriptor": "pd"}[k])
            node = node[2][0]
        elif k in ("Getter", "Setter", "ModifyAccessor"):
            flags.add({"Getter": "get", "Setter": "set", "ModifyAccessor": "modify"}[k])
            node = node[2][0]
        else:
            break
    if node[0] == "Variable":
        return "var", node[2][0], node, static, flags
    if node[0] == "Subscript":
        return "subscript", node[2][0], node, static, flags
    if node[0] == "Function":
        return "func", node[2][0], node, static, flags
    if node[0] in ("Allocator", "Constructor"):
        flags.add("fC" if node[0] == "Allocator" else "fc")
        return "init", node[2][0], node, False, flags
    if node[0] == "EnumCase":
        f = node[2][0]
        return "case", f[2][0], f, False, flags
    if node[0] in ("ProtocolConformanceDescriptor", "ProtocolWitnessTable"):
        return "conformance", node[2][0], None, False, flags
    if node[0] in ("BaseConformanceDescriptor", "AssociatedConformanceDescriptor", "AssociatedTypeDescriptor",
                   "OpaqueTypeDescriptor", "TypeMetadataAccessFunction", "NominalTypeDescriptor", "ProtocolDescriptor",
                   "MethodLookupFunction", "Metaclass", "Destructor", "TypeMetadata", "TypeMangling"):
        return node[0], node[2][0] if node[2] else node, node, False, flags
    return "unhandled", node, node, False, flags


class Model:
    def __init__(self, rows):
        self.rows = rows
        self.kinds = {}                      # path -> node kind, for every module
        self.arity = collections.Counter()   # path -> generic parameter count
        self.undecided = []                  # (raw name, reason)
        self.hashed = set()                  # types used as a Set element or a Dictionary key
        self.member_types = collections.defaultdict(set)  # protocol path -> associated type names a signature uses
        for name, tree in rows:
            for n in walk(tree):
                if n[0] in NOMINAL:
                    self.kinds[path_of(n)] = n[0]
                elif n[0].startswith("BoundGeneric"):
                    p, args = path_of(n), child(n, "TypeList")
                    self.arity[p] = max(self.arity[p], len(args[2]))
                    needs = {("Swift", "Set"): 1, ("Swift", "Dictionary"): 1, ("AppKit", "NSDiffableDataSourceSnapshot"): 2}
                    for key in map(unwrap, args[2][:needs.get(p, 0)]):
                        if key[0] in NOMINAL or key[0].startswith("BoundGeneric"):
                            self.hashed.add(path_of(key))
                elif n[0] == "DependentAssociatedTypeRef" and child(n, "Type"):
                    self.member_types[path_of(child(n, "Type"))].add(child(n, "Identifier")[1])
                elif n[0] == "Extension" and child(n, "DependentGenericSignature"):
                    count = max([int(x[2][1][1]) + 1 for x in walk(child(n, "DependentGenericSignature"))
                                 if x[0] == "DependentGenericParamType" and x[2][0][1] == "0"] or [0])
                    self.arity[path_of(n[2][1])] = max(self.arity[path_of(n[2][1])], count)
            self.generic_context(tree)
        # A requirement "T: P, T.Name" names the associated type through the signature's requirements.
        for _, tree in rows:
            self.signature_members(tree)

    def generic_context(self, tree):
        """A class, struct or enum whose member uses a parameter the member does not declare is generic."""
        what, ctx, node, _, _ = classify(tree)
        if what not in ("var", "func", "subscript", "init") or ctx[0] not in ("Structure", "Class", "Enum"):
            return
        own = any(c[0] == "DependentGenericParamCount" for n in walk(node) if n[0] == "DependentGenericSignature" for c in n[2])
        for n in walk(node):
            if n[0] == "DependentGenericParamType":
                depth, index = int(n[2][0][1]), int(n[2][1][1])
                if depth == 0 and not own:
                    self.arity[path_of(ctx)] = max(self.arity[path_of(ctx)], index + 1)
                elif depth == 1:
                    self.arity[path_of(ctx)] = max(self.arity[path_of(ctx)], 1)

    def signature_members(self, tree):
        for sig in (n for n in walk(tree) if n[0] == "DependentGenericType"):
            bounds = {}
            for r in sig[2][0][2]:
                if r[0] == "DependentGenericConformanceRequirement":
                    bounds.setdefault(repr(unwrap(r[2][0])), []).append(r[2][1])
            for n in walk(sig):
                if n[0] == "DependentMemberType":
                    name = child(n[2][1], "Identifier")[1]
                    for proto in bounds.get(repr(unwrap(n[2][0])), []):
                        if unwrap(proto)[0] == "Protocol":
                            self.member_types[path_of(proto)].add(name)

    def note(self, raw, reason):
        if (raw, reason) not in self.undecided:
            self.undecided.append((raw, reason))


# ---------------------------------------------------------------- rendering types

class Render:
    def __init__(self, model, protocol_self=False, names=None):
        self.model, self.names = model, names
        self.protocol_self = protocol_self

    def param(self, depth, index):
        if self.protocol_self and depth == 0 and index == 0:
            return "Self"
        if depth == 0 and self.names:
            return self.names[index]
        return "T%d_%d" % (depth, index)

    def name(self, path):
        mod, rest = path[0], [ident(x) for x in path[1:]]
        if mod == "__C":
            return tables.C_NAMES.get(path[1], path[1])
        return ".".join([mod] + rest)

    def type(self, node):
        node = unwrap(node)
        k, ch = node[0], node[2]
        if k in NOMINAL:
            return self.name(path_of(node))
        if k.startswith("BoundGeneric"):
            path = path_of(node)
            args = [self.type(a) for a in child(node, "TypeList")[2]]
            if path == ("Swift", "Optional"):
                return "%s?" % self.tight(child(node, "TypeList")[2][0])
            if path == ("Swift", "Array"):
                return "[%s]" % args[0]
            if path == ("Swift", "Dictionary"):
                return "[%s: %s]" % tuple(args)
            return "%s<%s>" % (self.name(path), ", ".join(args))
        if k == "DependentGenericParamType":
            return self.param(int(ch[0][1]), int(ch[1][1]))
        if k == "DependentMemberType":
            return "%s.%s" % (self.type(ch[0]), child(ch[1], "Identifier")[1])
        if k == "Tuple":
            return "(%s)" % ", ".join(self.element(e) for e in ch)
        if k in ("FunctionType", "NoEscapeFunctionType", "EscapingAutoClosureType", "AutoClosureType"):
            return self.function(node)
        if k == "ProtocolList":
            protos = [self.type(t) for t in ch[0][2]]
            return "any " + " & ".join(protos) if protos else "Any"
        if k == "ProtocolListWithAnyObject":
            protos = [self.type(t) for t in ch[0][2][0][2]]
            return "any " + " & ".join(protos + ["Swift.AnyObject"]) if protos else "Swift.AnyObject"
        if k == "ProtocolListWithClass":
            return "any " + " & ".join([self.type(ch[1])] + [self.type(t) for t in ch[0][2][0][2]])
        if k == "ExistentialMetatype":
            inner = self.type(ch[0])
            return "any (%s).Type" % inner[4:] if inner.startswith("any ") else "%s.Type" % inner
        if k == "Metatype":
            inner = self.type(ch[0])
            return "(%s).Type" % inner if inner.startswith("any ") or inner == "Any" else "%s.Type" % inner
        if k == "DynamicSelf":
            return "Self"
        if k == "ConstrainedExistential":
            proto = self.type(unwrap(ch[0])[2][0][2][0])
            same = [self.type(r[2][1]) for r in ch[1][2]]
            return "%s<%s>" % (proto, ", ".join(same))
        raise Undecided("type node %s not handled" % k)

    def tight(self, node):
        s = self.type(node)
        if unwrap(node)[0].endswith(("FunctionType", "ClosureType")) or s.startswith("any "):
            return "(%s)" % s
        return s

    def element(self, e):
        name = child(e, "TupleElementName")
        if child(e, "VariadicMarker"):
            return self.type(child(e, "Type")[2][0][2][1][2][0]) + "..."
        return ("%s: " % ident(name[1]) if name else "") + self.type(child(e, "Type"))

    def args(self, fn):
        """[(label in tuple or None, type node)] of a function type."""
        t = unwrap(child(fn, "ArgumentTuple")[2][0])
        if t[0] == "Tuple":
            return [(child(e, "TupleElementName"), unwrap(child(e, "Type")), child(e, "VariadicMarker")) for e in t[2]]
        return [(None, t, None)]

    def parameter(self, node, variadic=None):
        node = unwrap(node)
        k = node[0]
        if variadic:
            return self.type(child(node, "TypeList")[2][0]) + "..."
        if k == "FunctionType":
            return "@escaping " + self.function(node)
        if k == "EscapingAutoClosureType":
            return "@autoclosure @escaping " + self.function(node)
        if k == "AutoClosureType":
            return "@autoclosure " + self.function(node)
        if k == "InOut":
            return "inout " + self.type(node[2][0])
        if k == "Owned":
            return "__owned " + self.type(node[2][0])
        if k == "Shared":
            return "__shared " + self.type(node[2][0])
        return self.type(node)

    def effects(self, fn):
        return (" async" if child(fn, "AsyncAnnotation") else "") + (" throws" if child(fn, "ThrowsAnnotation") else "")

    def function(self, fn):
        params = ", ".join(self.parameter(t, v) for _, t, v in self.args(fn))
        return "(%s)%s -> %s" % (params, self.effects(fn), self.type(child(fn, "ReturnType")[2][0]))

    def where(self, sig):
        out = []
        for r in sig[2]:
            if r[0] == "DependentGenericConformanceRequirement":
                proto = self.type(r[2][1])
                out.append("%s: %s" % (self.type(r[2][0]), proto[4:] if proto.startswith("any ") else proto))
            elif r[0] == "DependentGenericSameTypeRequirement":
                out.append("%s == %s" % (self.type(r[2][0]), self.type(r[2][1])))
            elif r[0] != "DependentGenericParamCount":
                raise Undecided("requirement %s not handled" % r[0])
        return " where " + ", ".join(out) if out else ""

    def signature(self, type_node, depth):
        """(generic parameter list, where clause, function type node or plain type node)"""
        node = unwrap(type_node)
        if node[0] != "DependentGenericType":
            return "", "", node
        sig, inner = node[2][0], unwrap(node[2][1])
        count = sum(int(c[1]) for c in sig[2] if c[0] == "DependentGenericParamCount")
        gen = "<%s>" % ", ".join(self.param(depth, i) for i in range(count)) if count else ""
        return gen, self.where(sig), inner
