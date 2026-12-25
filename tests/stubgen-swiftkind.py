# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers
"""swiftkind: Swift symbol kinds and argument registers from demangled text."""
import os
import sys
import unittest

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "tools", "stubgen"))
from swiftkind import argspec, swift_kind

# Suffixes are appended to a neutral prefix; only the trailing operators matter.
KINDS = {
    'data': 'VMn VMV AAMc AAWP yA2CmFWC CMo CMm VMf VMp CMs QOMQ VMF VMB VMA VML AAMI VMP '
            'MXX MXM AAWG AAWp AAWV AAWz AAWL vpWvd vpWvi FTq VTb PTl PTn PTL vgTq '
            'Sivp SivpZ SivpMV SivpZMV VN CN ON GN _pN SiN SSN ytN _tN',
    'async_ptr': 'FTu FZTu FTjTu FTATu fCTu vgTu',
    'resume': 'FTQ0_ FTY1_ FTQ_ FTY12_ FTATQ0_',
    'function': 'yyF yyFZ VyACycfC CyACycfc CfD CfE Cfd CZfi Vfe vpfi vpZfi vpfP FfA_ FfA12_ '
                'FyyXEfU_ FyyXEfU0_ Ffu_ Ffu3_ Sivg SivgZ Sivs SivM Sivr Sivm Sivw SivW Sivx '
                'Sivy SivG Sivi SivsZ Sivau SivaO Sivlu Sivlo cig cisZ ciM VMa VMu VMr VMi CMU '
                'AAWa AAWI AAWl AAWt AAWT AAWb AAWZ VWOy VWOe FTj vgTj FTW FTR FTr FTA FTa FTo '
                'FTO FTD FTc',
    'unknown': 'V C O SiSg SicipZ cip XX Mz MX Wq Tz FTm N AAN fz_ Tu_ TQ0 vZ Mt',
}


class SwiftKind(unittest.TestCase):
    def test_suffix_table(self):
        for kind, suffixes in KINDS.items():
            for suffix in suffixes.split():
                with self.subTest(suffix=suffix):
                    self.assertEqual(swift_kind('$s3Mod1x' + suffix), kind)

    def test_prefixes(self):
        for prefix in ('_$s', '$s', '$S', '_$S'):
            self.assertEqual(swift_kind(prefix + '3Mod1fyyF'), 'function')

    def test_suffixes_that_look_like_something_else(self):
        for suffix, kind in (('AASTN', 'function'), ('AASQTN', 'function'),
                             ('yyFTEHF', 'unknown'), ('yyAHF', 'function'), ('SiN', 'data')):
            with self.subTest(suffix=suffix):
                self.assertEqual(swift_kind('$s3Mod1x' + suffix), kind)

    def test_not_swift(self):
        for name in ('', '$s', '_main', '_OBJC_CLASS_$_Foo', '_TtC3Mod3FooF', '_symbolic x3ModF',
                     '$ld$hide$os1.0$_$s3Mod1fyyF', '$e3Mod1fyyF', 's3Mod1fyyF'):
            with self.subTest(name=name):
                self.assertEqual(swift_kind(name), 'unknown')


CASES = [
    # plain functions, labels, effects
    ('Mod.Type.f(a: Swift.Int, _: Swift.String) throws -> ()', 'is'),
    ('Mod.Type.f(Swift.Int, Swift.Double) -> ()', 'id'),
    ('Mod.f(Swift.Float, CoreGraphics.CGFloat, Swift.UInt8, Swift.Bool) -> Swift.Int', 'ddii'),
    ('Mod.f(a: Swift.OpaquePointer, b: Swift.UnsafeRawPointer, '
     'c: Swift.UnsafeMutableRawPointer) throws -> ()', 'iii'),
    ('Mod.f(a: Swift.UnsafePointer<Swift.Int8>, b: Swift.UnsafeMutablePointer<A>) -> ()', 'ii'),
    ('Mod.f(a: [Mod.T], b: [Swift.String : Mod.T], c: Swift.Set<Mod.T>, '
     'd: Swift.Array<Swift.Int>) -> ()', 'iiii'),
    ('Mod.T.hash(into: inout Swift.Hasher) -> ()', 'i'),
    ('Mod.f(a: __owned Swift.String, __shared [A], c: sending Swift.Int, '
     'd: borrowing Swift.Int, e: consuming Swift.Int, f: inout sending Mod.T) -> ()', 'siiiii'),
    ('static Mod.T.f(Swift.Int64) -> Mod.T', 'i'),
    ('dispatch thunk of Mod.T.set(enabled: Swift.Bool, list: [Mod.T]?) throws -> ()', 'i'),
    ('dispatch thunk of static Mod.T.f(Swift.Int) -> ()', 'i'),
    ('(extension in Mod):Other.URL.set(named: Swift.String, value: A) throws -> ()', 's'),
    ('static (extension in Mod):Other.T< where A: ~Swift.Copyable>.f(Swift.Int) -> ()', 'i'),
    ('(extension in Mod):Swift.Array<A where A == [Swift.String : Mod.T]>.f(n: Swift.Int) -> ()',
     'i'),
    ('Mod.T.init(name: Swift.String, count: Swift.Int) throws -> Mod.T', 'si'),
    ('Mod.T.__allocating_init(limit: Swift.Int, rate: Swift.Double) -> Mod.T', 'id'),
    ('Mod.f<A, B where A: Swift.Sequence, A == B.Element>(B, n: Swift.Int) -> A', ''),
    ('Mod.f<A where A: Swift.Error>(n: Swift.Int, A) -> A', 'i'),
    # operators, private names
    ('static Mod.T.== infix(Mod.T, Mod.T) -> Swift.Bool', ''),
    ('static Mod.T.< infix(Swift.Int, Swift.Int) -> Swift.Bool', 'ii'),
    ('static Mod.T.> infix<A where A: Mod.P>(Swift.Int, A) -> Swift.Bool', 'i'),
    ('static Mod.T.<-> infix(Swift.Int, Swift.Int) -> ()', 'ii'),
    ('static Mod.T...< infix(Swift.Int, Swift.Int) -> ()', 'ii'),
    ('static Mod.T.! prefix(Swift.Bool) -> Swift.Bool', 'i'),
    ('Mod.T.(add in _2D7860C13C5E)<A where A: Mod.P>(Swift.Int, A) -> A', 'i'),
    # nesting
    ('Mod.f(a: Swift.Int, done: (Swift.Int, Swift.Int) -> (), b: Swift.Int) -> ()', 'i'),
    ('Mod.f(a: Swift.Int, b: (result: (), token: Mod.T), c: Swift.Int) -> ()', 'i'),
    ('Mod.f(a: [(Swift.Int) -> (Swift.Int, Swift.Int)], b: Swift.Set<Mod.G<A, B>>, '
     'c: Swift.Int) -> ()', 'iii'),
    ('Mod.f(a: Swift.Int) -> (Swift.String) -> ()', 'i'), ('Mod.f() -> (Swift.Int) -> ()', ''),
    # parameters that stop
    ('Mod.f(Swift.Int, Swift.Int?, Swift.Int) -> ()', 'i'), ('Mod.f(a: [Mod.T]?) -> ()', ''),
    ('Mod.f(a: [Mod.T].Index) -> ()', ''), ('Mod.f(a: Swift.Array<Mod.T>.Index) -> ()', ''),
    ('Mod.f(a: Swift.Int.Type) -> ()', ''), ('Mod.f(a: Any) -> ()', ''),
    ('Mod.f(a: __C.NSURL, b: Swift.Int) -> ()', ''),
    ('Mod.f(Swift.Int, Swift.CVarArg...) -> ()', 'i'), ('Mod.f([Mod.T]...) -> [Mod.T]', ''),
    ('Mod.f(a: Swift.Int, b: @autoclosure () -> Swift.String) -> ()', 'i'),
    ('Mod.f(a: isolated Swift.Actor?) -> ()', ''), ('Mod.T.init(newID: ()) -> Mod.T', ''),
    ('Mod.f() -> ()', ''),
    # whole-declaration rejects
    ('Mod.f(Swift.Int) throws(Mod.E) -> ()', ''), ('Mod.f(Swift.Int) async throws(B) -> ()', ''),
    ('Mod.f<each A>(Swift.Int, repeat A) -> ()', ''), ('@objc Mod.T.f(Swift.Int) -> ()', ''),
    ('@nonobjc Mod.T.f(Swift.Int) -> ()', ''), ('merged Mod.T.f(Swift.Int) -> ()', ''),
    ('partial apply for Mod.f(Swift.Int) -> ()', ''),
    ('reabstraction thunk helper from @callee_guaranteed (Swift.Int) -> () to ()', ''),
    ('closure #1 (Swift.Int) -> () in Mod.f() -> ()', ''),
    ('default argument 0 of Mod.f(a: Swift.Int) -> ()', ''),
    ('method descriptor for Mod.T.f(Swift.Int) -> ()', ''),
    ('enum case for Mod.E.a(Mod.E.Type) -> (Swift.Int) -> Mod.E', ''),
    ('property descriptor for Mod.T.subscript(Swift.Int) -> Mod.T', ''),
    ('type metadata accessor for Mod.T', ''),
    # accessors
    ('Mod.T.value.setter : Swift.Double', 'd'),
    ('static (extension in Mod):Other.T.name.setter : Swift.String', 's'),
    ('dispatch thunk of Mod.T.map.setter : [Swift.String : Mod.T]', 'i'),
    ('Mod.T.value.setter : Swift.Int?', ''), ('Mod.T.handler.setter : (Swift.Int) -> ()', ''),
    ('Mod.T.value.getter : Swift.Int', ''), ('Mod.T.value.modify : Swift.Int', ''),
    ('Mod.T.value.read : Swift.Int', ''), ('Mod.T.value : Swift.Int', ''), ('Mod.T.deinit', ''),
    ('Mod.T.subscript.getter : (Swift.Int) -> Swift.String', 'i'),
    ('Mod.T.subscript.getter : <A>(dynamicMember: Swift.Int) -> A', 'i'),
    ('Mod.T.subscript.setter : (Swift.String) -> Swift.Double', 'ds'),
    ('Mod.T.subscript.setter : <A where A: Mod.P>(Swift.Int, Swift.Int) -> Swift.Int', 'iii'),
    ('Mod.T.subscript.setter : (Swift.Int) -> Swift.Int?', ''),
    ('Mod.T.subscript.setter : (_: A, default: Swift.Int) -> Swift.Int', 'i'),
    ('Mod.T.subscript.modify : (Swift.Int) -> Swift.Int', ''),
]


class ArgSpec(unittest.TestCase):
    def check(self, cases):
        for line, expected in cases:
            with self.subTest(line=line):
                self.assertEqual(argspec(line), expected)

    def test_cases(self):
        self.check(CASES)

    def test_async_always_empty(self):
        # a hidden leading actor may be present without showing in either name
        self.check((line, '') for line in (
            'Mod.f(Swift.Int) async -> ()',
            'Mod.f(Swift.Int) async throws -> Swift.Int',
            'Mod.T.subscript.getter : (Swift.Int) async -> Swift.Int'))

    def test_tuple_results(self):
        self.check([
            ('Mod.gen2s<A>(Swift.String, A) -> (A, A)', ''),
            ('Mod.f(Swift.Int) -> (key: A, value: Swift.Int)', ''),
            ('Mod.f(Swift.Int) -> sending (Swift.Int, Mod.T)', ''),
            ('Mod.T.subscript.getter : (Swift.Int) -> (key: A, value: B)', ''),
            ('Mod.f(Swift.Int) -> (key: Swift.String, value: Swift.Int)', 'i'),
            ('Mod.f(Swift.Int) -> (A, B)?', 'i'),
            ('Mod.f(Swift.Int) -> [(A, B)]', 'i'),
            ('Mod.f(Swift.Int) -> (A, B) -> ()', 'i'),
            ('Mod.T.pair.setter : (Swift.Int, Mod.T)', ''),
            ('Mod.T.subscript.setter : (Swift.Int) -> (A, B)', ''),
        ])

    def test_method_named_like_an_accessor(self):
        self.check([
            ('Mod.R.setter(x: Swift.Int) -> Swift.String', 'i'),
            ('Mod.R.subscript.setter(x: Swift.Int) -> Swift.String', 'i'),
        ])


if __name__ == '__main__':
    unittest.main()
