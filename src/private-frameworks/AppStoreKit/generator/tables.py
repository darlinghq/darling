"""What the names cannot say, and what exists outside AppStoreKit. Every entry is a choice; UNDECIDED.tsv records the guesses."""
import os

# Swift spellings of imported C and Objective-C types.
C_NAMES = {
    "CGColorRef": "CGColor", "CGMutablePathRef": "CGMutablePath", "NSNotificationName": "NSNotification.Name",
    "NSAttributedStringKey": "NSAttributedString.Key", "NSObject": "NSObjectProtocol",
    "NSCollectionViewItemHighlightState": "NSCollectionViewItem.HighlightState",
    "NSUserDefaults": "UserDefaults",
    "NSVisualEffectMaterial": "NSVisualEffectView.Material", "NSVisualEffectBlendingMode": "NSVisualEffectView.BlendingMode",
}

def _sizes():
    with open(os.path.join(os.path.dirname(__file__), "protocol-sizes.txt")) as f:
        return {("AppStoreKit", n): int(s) for n, s in (l.split() for l in f if not l.startswith("#"))}


# Whether a protocol is class bound: measured for those in protocol-sizes.txt.
MEASURED = _sizes()

# Not measured (the App Store does not import their descriptors), so GUESS. 68 of the 111 measured ones are class bound,
# and no imported name shows a structure or enumeration that conforms to any of these. Classes conform to some of them
# and the others are named like roles of objects. The two data providers are not listed: the two measured protocols of
# the same kind in the same signature, SearchGhostHintDataProvider and SearchAdRotationDataProvider, are not class bound.
GUESSED_CLASS_BOUND = {("AppStoreKit", n) for n in (
    "ActiveStoreAccountProvider", "AdvertLifecycleMetricsReporter", "AppStateDataSourceProtocol", "ConfigurableImageView",
    "LayoutSectionProvider", "PageFacetsMetricsProvider", "PageRenderAssetLoader", "PaginatedPagePresenter",
    "ReloadableItemPagePresenter", "SubscriptionEntitlementsInterface", "TodayCardMediaWithArtwork", "UpdatablePresenter")}

# Superclasses are our guesses (PROVENANCE.md says what a wrong one does). The 7 first have an imported Objective-C
# metaclass, so they have an Objective-C ancestor. One relation between classes of AppStoreKit is declared, from the names
# alone: EventIgnoringBackgroundView from BackgroundView. guard.py reads it here.
SUPERCLASS = {("AppStoreKit", n): s for n, s in (
    ("BaseView", "NSView"), ("ButtonView", "NSView"), ("ClickableView", "NSView"), ("BackgroundView", "NSView"),
    ("ImageButtonView", "NSView"), ("BaseCollectionViewCell", "NSView"), ("ShelfContextMenu", "NSObject"),
    ("DynamicTypeTextField", "NSTextField"), ("OverlayViewController", "NSViewController"),
    ("ArtworkView", "NSView"), ("DirectionalImageView", "NSImageView"),
    ("EventIgnoringBackgroundView", "BackgroundView"), ("CollectionViewCellContentView", "NSView"),
    ("SeparatorSupplementaryView", "NSView"), ("WordmarkView", "NSView"), ("AchievementGroupView", "NSView"))}
OVERRIDES = {
    ("AppStoreKit", "DynamicTypeTextField"): {"font", "alignment", "allowsVibrancy"},
    ("AppStoreKit", "ArtworkView"): {"frame"},
}
# Generic parameter names of types of other modules, for extensions of them.
FOREIGN_PARAMS = {("JetEngine", "StatePath"): ["Component"], ("Swift", "Array"): ["Element"],
                  ("JetEngine", "ActionDispatcher"): ["Graph"]}


def opaque(path, member):
    """(protocol of an opaque result, concrete type the stopped body names)."""
    if member == "layout":
        return "JetUI.PrimitiveLayout", "NotWrittenLayout"
    return "SwiftUI.View", "Swift.Never"


# Requirements of protocols of other modules, as witnesses: (member name, declaration). %s is the conforming type.
EQUATABLE = [("==", "public static func == (p0: %s, p1: %s) -> Swift.Bool { notWritten(\"%s.==\") }")]
HASHABLE = EQUATABLE + [("hash", "public func hash(into p0: inout Swift.Hasher) { notWritten(\"%s.hash\") }")]
_SIZE = "p0: CGSize, in p1: any JetUI.JetTraitEnvironment"
WITNESSES = {
    ("Swift", "Equatable"): EQUATABLE,
    ("Swift", "Hashable"): HASHABLE,
    ("Swift", "RawRepresentable"): [
        ("rawValue", "public var rawValue: Swift.String { notWritten(\"%s.rawValue\") }"),
        ("init(rawValue)", "public init?(rawValue p0: Swift.String) { notWritten(\"%s.init(rawValue:)\") }")],
    ("Swift", "OptionSet"): [
        ("rawValue", "public var rawValue: Swift.Int { notWritten(\"%s.rawValue\") }"),
        ("init(rawValue)", "public init(rawValue p0: Swift.Int) { notWritten(\"%s.init(rawValue:)\") }"),
    ],
    ("JetEngine", "PageModel"): [("pageMetrics", "public var pageMetrics: JetEngine.PageMetrics { notWritten(\"%s.pageMetrics\") }")],
    ("JetEngine", "ViewModel"): [("impressionMetrics", "public var impressionMetrics: JetEngine.ImpressionMetrics? { notWritten(\"%s.impressionMetrics\") }")],
    ("JetEngine", "Stateful"): [("init()", "public init() { notWritten(\"%s.init()\") }")],
    ("JetEngine", "MetricsEventRecorder"): [("record", "public func record(_ p0: JetEngine.LintedMetricsEvent, topic p1: Swift.String?) { notWritten(\"%s.record\") }")],
    ("JetEngine", "Logger"): [("write", "public func write(_ p0: JetEngine.LogMessage, level p1: Swift.String) { notWritten(\"%s.write\") }")],
    ("JetEngine", "TaskScheduler"): [("schedule", "public func schedule(_ p0: @escaping () -> Void) { notWritten(\"%s.schedule\") }")],
    ("JetEngine", "AnyPreferenceKey"): [("lookupName", "public var lookupName: Swift.String { notWritten(\"%s.lookupName\") }")],
    ("JetEngine", "Preferences"): [
        ("removeValue", "public func removeValue(forKey p0: any JetEngine.AnyPreferenceKey) { notWritten(\"%s.removeValue\") }"),
        ("object", "public func object(forKey p0: Swift.String) -> Any? { notWritten(\"%s.object\") }"),
        ("set", "public func set(_ p0: Any?, forKey p1: Swift.String) { notWritten(\"%s.set\") }")],
    ("SwiftUI", "View"): [("body", "public var body: some SwiftUI.View { return notWrittenValue(\"%s.body\") as Swift.Never }")],
    ("JetUI", "Measurable"): [("measurements", "public func measurements(fitting " + _SIZE + ") -> JUMeasurements { notWritten(\"%s.measurements\") }")],
    ("JetUI", "Placeable"): [
        ("measure", "public func measure(toFit p0: CGSize, with p1: JUTraitCollection) -> JUMeasurements { notWritten(\"%s.measure\") }"),
        ("place", "public func place(at p0: CGRect, with p1: JUTraitCollection) { notWritten(\"%s.place\") }")],
    ("JetUI", "Layout"): [("placeChildren", "public func placeChildren(relativeTo p0: CGRect, in p1: any JetUI.JetTraitEnvironment) -> JetUI.LayoutRect { notWritten(\"%s.placeChildren\") }")],
    ("JetUI", "CustomLayout"): [("layout", "public var layout: some JetUI.PrimitiveLayout { return notWrittenValue(\"%s.layout\") as NotWrittenLayout }")],
}
