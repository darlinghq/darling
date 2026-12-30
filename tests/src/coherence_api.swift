// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Coherence
import Darwin
import Foundation

var passed = 0
var failed = 0

func check(_ cond: Bool, _ msg: String) {
    if cond { passed += 1 } else { failed += 1; print("FAIL: \(msg)") }
}

private enum SampleEnum: Int, CRCodable, CRValue, Codable, Hashable { case alpha = 0, beta = 1 }

private enum SampleCodingKey: Int, CRCodingKey {
    case title = 1, count = 2
    var stringValue: String { self == .title ? "title" : "count" }
    init?(stringValue: String) {
        switch stringValue { case "title": self = .title; case "count": self = .count; default: return nil }
    }
    var intValue: Int? { rawValue }
    init?(intValue: Int) { self.init(rawValue: intValue) }
}

private struct SampleValueStruct: CRExtendableValueStruct, Equatable {
    typealias CodingKeys = SampleCodingKey
    typealias ObservableDifference = CRValueObservableDifference
    var title: String
    var count: Int
    var additionalFields: [Int: AnyCRValue] = [:]

    init(title: String, count: Int, additionalFields: [Int: AnyCRValue] = [:]) {
        self.title = title; self.count = count; self.additionalFields = additionalFields
    }
    init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        title = try c.decode(String.self, forKey: .title)
        count = try c.decode(Int.self, forKey: .count)
    }
    func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: CodingKeys.self)
        try c.encode(title, forKey: .title)
        try c.encode(count, forKey: .count)
    }
}

private struct BoldAttrKey: CRAttributeStringKey {
    typealias Value = Bool
    static var name: String { "bold" }
}
private struct SizeAttrKey: CRAttributeStringKey {
    typealias Value = Int
    static var name: String { "size" }
}
private struct TestAttrScope: CRAttributeStringAttributeScope {
    var bold = BoldAttrKey()
    var size = SizeAttrKey()
    static var attributeTypes: [String: any CRAttributeStringDecodingKey.Type] {
        ["bold": BoldAttrKey.self, "size": SizeAttrKey.self]
    }
}
private final class RefCollector: ReferenceVisitor {
    var refs: [CRKeyPath] = []
    func visit(_ ref: CRKeyPath) { refs.append(ref) }
}

private struct EmptyStruct: CRStruct_0 {
    typealias ObservableDifference = CRValueObservableDifference
    typealias MutatingAction = Void
    typealias Partial = CRStructMergeableDelta_0<EmptyStruct>
    var additionalFields: [String: AnyCRDT] = [:]
    init() {}
}
private struct OneFieldStruct: CRStruct_1 {
    typealias ObservableDifference = CRValueObservableDifference
    typealias Type_1 = CRRegister<String>
    static var fields: (String, WritableKeyPath<OneFieldStruct, CRRegister<String>>) { ("name", \.name) }
    var name = CRRegister("")
    var additionalFields: [String: AnyCRDT] = [:]
    init() {}
}
private struct TwoFieldStruct: CRStruct_2 {
    typealias ObservableDifference = CRValueObservableDifference
    typealias Type_1 = CRRegister<String>
    typealias Type_2 = CRMaxRegister<Int>
    static var fields: ((String, WritableKeyPath<TwoFieldStruct, CRRegister<String>>), (String, WritableKeyPath<TwoFieldStruct, CRMaxRegister<Int>>)) {
        (("title", \.title), ("score", \.score))
    }
    var title = CRRegister("")
    var score = CRMaxRegister(0)
    var additionalFields: [String: AnyCRDT] = [:]
    init() {}
}
private struct SevenFieldStruct: CRStruct_7 {
    typealias ObservableDifference = CRValueObservableDifference
    typealias Type_1 = CRRegister<Int>; typealias Type_2 = CRRegister<Int>; typealias Type_3 = CRRegister<Int>
    typealias Type_4 = CRRegister<Int>; typealias Type_5 = CRRegister<Int>; typealias Type_6 = CRRegister<Int>
    typealias Type_7 = CRRegister<Int>
    static var fields: (
        (String, WritableKeyPath<SevenFieldStruct, CRRegister<Int>>),
        (String, WritableKeyPath<SevenFieldStruct, CRRegister<Int>>),
        (String, WritableKeyPath<SevenFieldStruct, CRRegister<Int>>),
        (String, WritableKeyPath<SevenFieldStruct, CRRegister<Int>>),
        (String, WritableKeyPath<SevenFieldStruct, CRRegister<Int>>),
        (String, WritableKeyPath<SevenFieldStruct, CRRegister<Int>>),
        (String, WritableKeyPath<SevenFieldStruct, CRRegister<Int>>)
    ) { (("f1", \.f1), ("f2", \.f2), ("f3", \.f3), ("f4", \.f4), ("f5", \.f5), ("f6", \.f6), ("f7", \.f7)) }
    var f1 = CRRegister(1), f2 = CRRegister(2), f3 = CRRegister(3), f4 = CRRegister(4)
    var f5 = CRRegister(5), f6 = CRRegister(6), f7 = CRRegister(7)
    var additionalFields: [String: AnyCRDT] = [:]
    init() {}
}

@main
struct CoherenceAPITest {
    static func main() {
        let ctx = CRContext.newTransientContext(uniqueAssetManager: true, encryptionDelegate: nil)

        // 1. CRKeyPath & CREncoder / CRDecoder + OOM count protection
        let id1 = UUID()
        let kp1 = CRKeyPath(id1)
        let composite = CRKeyPath([kp1, CRKeyPath(UUID())])
        check(kp1.uuid == id1 && kp1.rawValue.count == 16 && composite.components?.count == 2, "CRKeyPath")
        do {
            let enc = CREncoder(context: ctx, version: .version4)
            let vc = try enc.valueContainer()
            try vc.encode(Data([1, 2, 3]))
            try vc.encode("hello")
            try vc.encode(Int64(-42))
            let dc = try CRDecoder(data: enc.encodedData()).valueContainer()
            let d1 = try dc.decode(Data.self), s1 = try dc.decode(String.self), i1 = try dc.decode(Int64.self)
            check(d1 == Data([1, 2, 3]) && s1 == "hello" && i1 == -42, "CRDecoder round-trip")
            var threwEOF = false
            do { _ = try dc.decode(Int64.self) } catch { threwEOF = true }
            check(threwEOF, "CRDecoder throws on EOF")
            // Crafted 9-byte huge count must throw invalidData (no OOM)
            let badEnc = CREncoder(context: ctx, version: .version4)
            try badEnc.valueContainer().encode(Int64.max)
            var threwBadCount = false
            do { _ = try [Int](from: CRDecoder(data: badEnc.encodedData())) } catch { threwBadCount = true }
            check(threwBadCount, "Array CRDecoder rejects huge count")
        } catch {
            check(false, "CREncoder/CRDecoder failed: \(error)")
        }

        // 2. CRExtensible, CRCodingKey, CRValueStruct
        let knownExt = CRExtensible<SampleEnum>(.beta)
        let unknownExt = CRExtensible<SampleEnum>(rawValue: 99)
        check(knownExt.rawValue == 1 && unknownExt.rawValue == 99 && knownExt != unknownExt, "CRExtensible")
        check(SampleCodingKey.intCases == [1, 2], "IntCaseIterable.intCases")
        let vs = SampleValueStruct(title: "doc", count: 7, additionalFields: [9: AnyCRValue("extra")])
        do {
            let decoded = try SampleValueStruct(serializedData: try vs.serializedData(ctx, version: .version3))
            check(decoded.title == "doc" && decoded.count == 7, "CRValueStruct round-trip")
        } catch { check(false, "CRValueStruct failed: \(error)") }
        _ = UnknownProperties(); _ = UnknownValueProperties()

        // 3. CRRegister (incl. LWW nil write + idempotent delta) & CRMaxRegister
        var r1 = CRRegister("a"); var r2 = r1; r2.wrappedValue = "b"
        if let d = r2.delta(ctx, from: r1) {
            check(r1.merge(delta: d) && !r1.merge(delta: d) && r1.wrappedValue == "b", "CRRegister idempotent delta merge")
        } else { check(false, "CRRegister delta missing") }
        if let undo = r1.actionUndoingDifference(from: CRRegister("a")) {
            r1.apply(undo); check(r1.wrappedValue == "a", "CRRegister undo")
        } else { check(false, "CRRegister undo missing") }
        var optA = CRRegister<String?>("hello")
        var optB = optA; optB.wrappedValue = nil
        let optRes: MergeResult = optA.merge(optB)
        check(optRes.changed && optA.wrappedValue == nil, "CRRegister LWW nil overwrite")

        var maxR = CRMaxRegister(5); maxR.wrappedValue = 3
        check(maxR.wrappedValue == 5, "CRMaxRegister ignores smaller")
        maxR.wrappedValue = 12
        let maxRes: MergeResult = maxR.merge(CRMaxRegister(20))
        check(maxRes.changed && maxR.wrappedValue == 20 && maxR.projectedValue.wrappedValue == 20, "CRMaxRegister merge")

        // 4. CRSet (incl. decode dedup) & CROrderedSet (incl. contiguous insert(contentsOf:at:))
        var crSet = CRSet<String>(); check(crSet.isEmpty, "CRSet empty")
        crSet.insert("x"); check(crSet.count == 1, "CRSet insert")
        do {
            let dupEnc = CREncoder(context: ctx, version: .version4)
            try ["a", "a", "b"].encode(to: dupEnc)
            let dedupSet = try CRSet<String>(from: CRDecoder(data: dupEnc.encodedData()))
            check(dedupSet.count == 2, "CRSet.init(from:) deduplicates")
        } catch { check(false, "CRSet decode failed: \(error)") }

        var oset = CROrderedSet(["a", "b", "c", "d"])
        oset.insert(contentsOf: ["a", "x"], at: 3)
        check(Array(oset) == ["b", "c", "a", "x", "d"], "CROrderedSet contiguous insert(contentsOf:at:)")
        oset.move(from: 4, to: 0)
        check(oset.first == "d" && oset.contains("a") && oset.index(where: { $0 == "x" }) == 4, "CROrderedSet move/index")
        check(!oset.merge(delta: CROrderedSet<String>.Delta(elements: ["a", "b"])), "CROrderedSet subset delta returns false")
        oset.remove(at: 0); check(oset.remove("x") == "x", "CROrderedSet remove")

        // 5. CRDictionary & CROrderedDictionary
        var dict = CRDictionary<String, CRRegister<Int>>()
        dict["k1"] = CRRegister(10); let dictBefore = dict
        dict["k2"] = CRRegister(20); dict["k1"] = CRRegister(11)
        if let diff = dict.observableDifference(from: dictBefore) {
            check(diff.addedKeys == ["k2"] && diff.contents["k1"] == .changed && diff._coherence_abi_contents()["k1"] == .changed,
                  "CRDictionary ObservableDifference + ABI getter")
        } else { check(false, "CRDictionary diff missing") }
        check(dict.removeValue(forKey: "k2")?.wrappedValue == 20 && dict.count == 1, "CRDictionary removeValue")

        var odict = CROrderedDictionary<String, CRRegister<Int>>()
        odict.append(value: CRRegister(1), forKey: "one")
        odict.insert(value: CRRegister(0), forKey: "zero", at: 0)
        check(odict.count == 2 && odict.insertionCount == 2 && odict[0].wrappedValue == 0, "CROrderedDictionary")
        odict.move(from: 0, to: 1); odict.removeValue(forKey: "zero")
        check(odict.count == 1 && odict["one"]?.wrappedValue == 1, "CROrderedDictionary move/remove")

        // 6. CRAttributedString (incl. overflow/negative NSRange + Delta invariant)
        var attrStr = CRAttributedString<TestAttrScope>("Hello World")
        var attrs = CRAttributedString<TestAttrScope>.Attributes(); attrs.bold = true; attrs.size = 14
        attrStr.addAttributes(attrs, range: NSRange(location: 0, length: 5))
        attrStr.addAttributes(attrs, range: NSRange(location: NSNotFound, length: 1))
        attrStr.setAttributes(nil, range: NSRange(location: -5, length: 10))
        var eff = NSRange(location: 0, length: 0)
        let readAttrs = attrStr.attributes(at: 2, effectiveRange: &eff)
        check(readAttrs.bold == true && readAttrs.size == 14 && eff == NSRange(location: 0, length: 5), "CRAttributedString attrs + safe NSRange")
        let runsList = Array(attrStr.runs)
        check(runsList.count == 2 && runsList[0].bold == true && runsList[1].bold == nil, "CRAttributedString runs")
        check(attrStr[0..<5].bold == true && attrStr.range(of: attrStr.cursor(range: 0..<5)) == 0..<5, "CRAttributedString sub/cursor")
        attrStr.replaceSubrange(5..<11, with: "!")
        check(attrStr.attributedString.string == "Hello!", "CRAttributedString replaceSubrange")
        check(attrStr.merge(delta: CRAttributedString<TestAttrScope>.Delta(text: "Hi")), "CRAttributedString Delta merge")
        check(attrStr.attributes(at: 0, effectiveRange: nil).bold == nil && attrStr.count == 2, "CRAttributedString Delta normalizes attrs")

        // 7. Capsule, Ref (incl. throwing _modify write-back) & CRStruct_0..7
        var s2 = TwoFieldStruct(); s2.title.wrappedValue = "v1"; s2.score.wrappedValue = 10
        check(TwoFieldStruct.fieldKeys == ["title", "score"] && SevenFieldStruct.fieldKeys.count == 7 && EmptyStruct.fieldKeys.isEmpty, "CRStruct fieldKeys")
        var cap = Capsule(s2, id: "root-1"); let capSnap = cap.copy()
        var refToken: Ref<OneFieldStruct>? = nil
        enum TestErr: Error { case boom }
        func mutateThenThrow(_ target: inout OneFieldStruct) throws {
            target.name.wrappedValue = "written-before-throw"
            throw TestErr.boom
        }
        cap.mutate { ref in
            ref.title.wrappedValue = "v2"; ref.score.wrappedValue = 42
            let r = Ref(ref, OneFieldStruct(), id: CRKeyPath(UUID()))
            do { try mutateThenThrow(&r[ref]) } catch {}
            refToken = r
        }
        check(cap.title.wrappedValue == "v2" && cap.score.wrappedValue == 42, "Capsule mutate")
        if let r = refToken {
            check(cap[r].name.wrappedValue == "written-before-throw" && Ref<OneFieldStruct>.canContainReferences, "Ref _modify defer write-back")
            let col = RefCollector(); r.visitReferences(col)
            check(col.refs == [r.id], "Ref.visitReferences")
        } else { check(false, "Ref missing") }
        if let delta = cap.delta(ctx, from: capSnap) {
            var rebuilt = capSnap.copy()
            check(rebuilt.merge(delta: delta) && rebuilt.score.wrappedValue == 42, "Capsule delta merge")
        } else { check(false, "Capsule delta missing") }
        do {
            let sig = Data("COH1".utf8)
            let bytes = try cap.serializedData(ctx, version: .version4, allowedAppFormats: [1], fileSignature: sig)
            let restored = try Capsule<TwoFieldStruct>(serializedData: bytes, allowedAppFormats: [1], fileSignature: sig)
            check(restored.title.wrappedValue == "v2" && restored.score.wrappedValue == 42, "Capsule round-trip")
            var badSig = false
            do { _ = try Capsule<TwoFieldStruct>(serializedData: bytes, allowedAppFormats: [1], fileSignature: Data("NOPE".utf8)) } catch { badSig = true }
            check(badSig, "Capsule rejects bad signature")
        } catch { check(false, "Capsule serialization failed: \(error)") }

        // Serialized data keeps the attributes of a string and what was written through a Ref
        do {
            typealias Text = CRAttributedString<TestAttrScope>
            var styled = Text("Hello World")
            var bold = Text.Attributes(); bold.bold = true; bold.size = 14
            styled.addAttributes(bold, range: NSRange(location: 6, length: 5))
            let restored = try Text(serializedData: try styled.serializedData(ctx, version: .version4))
            check(restored == styled && restored.attributes(at: 6, effectiveRange: nil).size == 14
                  && restored.attributes(at: 0, effectiveRange: nil).bold == nil, "CRAttributedString keeps attributes")
            if let delta = styled.delta(ctx, from: Text("Hello World")) {
                let decoded = try Text.Delta(serializedData: try delta.deltaSerializedData(ctx, version: .version4))
                var target = Text("Hello World")
                check(target.merge(delta: decoded) && target == styled, "CRAttributedString.Delta keeps attributes")
            } else { check(false, "CRAttributedString delta missing") }

            var doc = Capsule(TwoFieldStruct(), id: "root-2")
            var token: Ref<OneFieldStruct>? = nil
            doc.mutate { ref in
                let r = Ref(ref, OneFieldStruct(), id: CRKeyPath(UUID()))
                r[ref].name.wrappedValue = "written-through-ref"
                token = r
            }
            var reloaded = try Capsule<TwoFieldStruct>(serializedData: try doc.serializedData(ctx, version: .version4))
            reloaded = try Capsule<TwoFieldStruct>(serializedData: try reloaded.serializedData(ctx, version: .version4))
            if let r = token {
                check(reloaded[r].name.wrappedValue == "written-through-ref", "Capsule keeps values written through a Ref")
                reloaded.mutate { ref in r[ref].name.wrappedValue = "changed-after-reload" }
                let again = try Capsule<TwoFieldStruct>(serializedData: try reloaded.serializedData(ctx, version: .version4))
                check(again[r].name.wrappedValue == "changed-after-reload", "Ref written after a reload")
            } else { check(false, "Ref missing") }

            var extra = EmptyStruct()
            extra.additionalFields["more"] = AnyCRDT(payload: Data([1, 2]))
            let json = try JSONDecoder().decode([String: Data].self, from: try JSONEncoder().encode(extra))
            check(json == ["more": Data([1, 2])], "CRStruct_0 Encodable writes its fields")
        } catch { check(false, "round-trip failed: \(error)") }

        // 8. Direct dladdr + dlsym ownership verification on loaded Coherence image
        let keySymbols = [
            "$s9Coherence4CRDTMp", "$s9Coherence6CRTypeMp", "$s9Coherence9CRCodableMp",
            "$s9Coherence7CRValueMp", "$s9Coherence11CRMergeableMp", "$s9Coherence11PartialCRDTMp",
            "$s9Coherence9CRContextCMa", "$s9Coherence9CRKeyPathVMa", "$s9Coherence10AnyCRValueVMa",
            "$s9Coherence12CRExtensibleOMa", "$s9Coherence10CRRegisterVMa", "$s9Coherence13CRMaxRegisterVMa",
            "$s9Coherence5CRSetVMn", "$s9Coherence12CROrderedSetVMa", "$s9Coherence12CRDictionaryVMa",
            "$s9Coherence12CRDictionaryV20ObservableDifferenceV8contentsSDyxAdA6CRTypePQy_Gvg",
            "$s9Coherence19CROrderedDictionaryVMa", "$s9Coherence18CRAttributedStringVMa",
            "$s9Coherence7CapsuleVMa", "$s9Coherence7CapsuleV3RefC4rootxvg", "$s9Coherence7CapsuleV3RefC4rootxvM",
            "$s9Coherence7CapsuleV3RefC13dynamicMemberqd__s15WritableKeyPathCyxqd__G_tcluig",
            "$s9Coherence7CapsuleV3RefC13dynamicMemberqd__s15WritableKeyPathCyxqd__G_tcluis",
            "$s9Coherence7CapsuleV3RefC13dynamicMemberqd__s15WritableKeyPathCyxqd__G_tcluiM",
            "$s9Coherence3RefVMa", "$s9Coherence10CRStruct_0Mp", "$s9Coherence10CRStruct_1Mp",
            "$s9Coherence10CRStruct_2Mp", "$s9Coherence10CRStruct_3Mp", "$s9Coherence10CRStruct_4Mp",
            "$s9Coherence10CRStruct_5Mp", "$s9Coherence10CRStruct_6Mp", "$s9Coherence10CRStruct_7Mp",
            "$s9Coherence24CRStructMergeableDelta_6VMa",
        ]
        var info = Dl_info()
        let firstAddr = dlsym(UnsafeMutableRawPointer(bitPattern: -2), keySymbols[0])
        var handle: UnsafeMutableRawPointer? = nil
        if let addr = firstAddr, dladdr(addr, &info) != 0, let fname = info.dli_fname {
            let path = String(cString: fname)
            let ok = path.hasSuffix("/Coherence.framework/Versions/A/Coherence") || path.hasSuffix("/Coherence.framework/Coherence")
            check(ok, "resolved image is Coherence (\(path))")
            if ok { handle = dlopen(fname, RTLD_NOLOAD | RTLD_LAZY) }
        }
        check(handle != nil, "Coherence framework image loaded")
        if let h = handle {
            defer { dlclose(h) }
            for sym in keySymbols {
                let symAddr = dlsym(h, sym)
                var symInfo = Dl_info()
                check(symAddr != nil && dladdr(symAddr, &symInfo) != 0 && symInfo.dli_fbase == info.dli_fbase, "symbol in Coherence: \(sym)")
            }
        }

        if failed == 0 {
            print("PASS: coherence_api (\(passed)/\(passed) checks)")
        } else {
            print("FAIL: coherence_api (\(passed) passed, \(failed) failed)")
            exit(1)
        }
    }
}
