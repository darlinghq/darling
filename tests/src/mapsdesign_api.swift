// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import CoreGraphics
import Darwin
import Foundation
import MapsDesign
import SwiftUI
import UIKit

private var passed = 0
private var failed = 0

private func check(_ cond: @autoclosure () -> Bool, _ name: String) {
    if cond() {
        passed += 1
    } else {
        print("FAIL: \(name)")
        failed += 1
    }
}

private struct CustomImageProvider: ImageProviding {
    let tag: String

    func placeholderImage(for specs: ImageProvidingSpecs) -> UIImage? {
        nil
    }

    func fetchImage(for specs: ImageProvidingSpecs, imageLoaded: @escaping (UIImage?) -> Void) {
        imageLoaded(nil)
    }
}

private struct DefaultListCell: ListCellProviding {
    let id = UUID()
    let richTextViews: [[RichTextViewModel]] = []
}

private struct SamplePinnedTile: PinnedTileViewModelProviding {
    let id: String
    let pinnedTileImageProvider: any ImageProviding
    let isSuggestion: Bool
    let isSymbolImage: Bool
    let title: String
    let subtitle: String?
}

@main
struct MapsDesignAPITest {
    static func main() {
        // 1. Constants, layout configs, NaN/negative guards, ImageProviding, Color/UIImage helpers
        check(MapsDesignConstants.ColumnViews.containerSize(for: 390) == .compact, "containerSize compact")
        check(MapsDesignConstants.ColumnViews.containerSize(for: 768) == .regular, "containerSize regular")
        check(MapsDesignConstants.ColumnViews.containerSize(for: .nan) == .compact, "containerSize NaN safe")

        let mhGuides = MapsDesignConstants.ColumnViews.MapsHome.userGuidesColumnViewConfig(itemCount: 4, containerSize: .regular)
        let mhPinned = MapsDesignConstants.ColumnViews.MapsHome.pinnedColumnViewConfig(itemCount: 6, containerSize: .compact)
        let shNearby = MapsDesignConstants.ColumnViews.SearchHome.findNearbyColumnViewConfig(itemCount: 5, containerSize: .regular)
        check(mhGuides.columnCount == 3 && mhPinned.columnCount == 4 && shNearby.columnCount == 5, "ColumnViews configs")

        let guardedCol = ColumnViewConfig(itemCount: -3, columnCount: 0, span: 0, aspectRatio: nil, padding: .nan, gutter: -5)
        check(guardedCol.itemCount == 0 && guardedCol.columnCount == 1 && guardedCol.span == 1 && guardedCol.padding == 0 && guardedCol.gutter == 0, "ColumnViewConfig guards")
        let guardedGrid = GridLayoutConfig(itemCount: -2, columnCount: 0, gutter: .nan, padding: -.infinity)
        check(guardedGrid.itemCount == 0 && guardedGrid.columnCount == 1 && guardedGrid.gutter == 0 && guardedGrid.padding == 0, "GridLayoutConfig guards")

        let glNormal = MapsDesignConstants.GridLayouts.visitedPlacesLocationsGridLayoutConfig(count: 8, dynamicType: .medium)
        let glAX = MapsDesignConstants.GridLayouts.visitedPlacesByCategoryGridLayoutConfig(count: 8, dynamicType: .accessibility3)
        let glCur = MapsDesignConstants.GridLayouts.visitedPlacesCurrentYearGridLayoutConfig(count: 3)
        let glPrev = MapsDesignConstants.GridLayouts.visitedPlacesPreviousYearGridLayoutConfig(count: 2)
        check(glNormal.columnCount == 2 && glAX.columnCount == 1 && glCur.itemCount == 3 && glPrev.itemCount == 2, "GridLayouts configs")
        check(!MapsDesignConstants.Image.VisitedPlaces.cityPlaceholder.isEmpty && !MapsDesignConstants.Image.Guides.favorites.isEmpty, "Image constants")
        check(MapsDesignConstants.Sizes.cardButtonHeight() > 0 && MapsDesignConstants.Sizes.userProfileImageSize.width > 0, "Sizes constants")
        check(MapsDesignConstants.Spacing.gridHorizontalPadding > 0 && MapsDesignConstants.Spacing.discreetListRowSpacing > 0, "Spacing constants")
        _ = MapsDesignConstants.Colors.defaultButtonTintColor()
        check(Color.mapsDesignColor("tint") == .blue && Color.mapsDesignColor("destructive") == .red && Color.mapsDesignColor("") == .primary && Color.mapsDesignColor("unknown") == .primary, "Color.mapsDesignColor")
        check(UIImage.mapsDesignImage("") == nil, "mapsDesignImage empty returns nil")

        let img = UIImage()
        let specs = ImageProvidingSpecs(displayScale: 2.0, preferredSize: CGSize(width: 40, height: 40), darkMode: true)
        check(specs.displayScale == 2.0 && specs.preferredSize.width == 40 && specs.darkMode, "ImageProvidingSpecs")
        check(img.placeholderImage(for: specs) === img, "UIImage ImageProviding placeholder")
        var fetchedImg: UIImage?
        img.fetchImage(for: specs) { fetchedImg = $0 }
        check(fetchedImg === img, "UIImage ImageProviding fetch")

        let optImg: UIImage? = img
        let nilImg: UIImage? = nil
        var optFetched: UIImage?
        optImg.fetchImage(for: specs) { optFetched = $0 }
        check(optImg.placeholderImage(for: specs) === img && optFetched === img && nilImg.placeholderImage(for: specs) == nil, "Optional<UIImage> ImageProviding")

        let composer = ImageComposerViewModel.cityPlaceholder(image: img, colorGradient: (start: .blue, end: .green))
        check(composer.image === img, "ImageComposerViewModel.cityPlaceholder")

        let mdImage = MapsDesignImage(
            imageProvider: CustomImageProvider(tag: "hero"),
            aspectRatio: .fit,
            imageAlignment: .center,
            resizable: true,
            placeholderContentViewBuilder: { Text("Loading") },
            onImageLoaded: nil
        )
        _ = mdImage.body
        _ = VerticalSpacing(.large).body
        check(VerticalSpacing.SpacingSize.large > VerticalSpacing.SpacingSize.small, "VerticalSpacing.SpacingSize")
        _ = Badge(text: "NEW").body
        let platter = InsetGroupedUIPlatter(topLeft: 8, topRight: -4, bottomLeft: .nan, bottomRight: .infinity)
        check(platter.topLeft == 8 && platter.topRight == 0 && platter.bottomLeft == 0 && platter.bottomRight == 0, "InsetGroupedUIPlatter corner clamping")
        _ = platter.body
        _ = EnrichmentBackgroundModifier()

        // 2. ListCellProviding, ListCellViewModel, RichTextType, Accessories, CellAction, Cells
        let defCell = DefaultListCell()
        check(defCell.active && !defCell.isSelected && !defCell.allowsFullSwipe && defCell.menuActions.isEmpty && defCell.title == nil, "ListCellProviding defaults")

        var actionFired = false
        let cellAct = CellAction(
            title: "Pin",
            systemImage: "pin",
            action: { _ in actionFired = true },
            style: .tintable(.blue),
            placement: .quickAction,
            hasDivider: true,
            actionAXID: .button("pin")
        )
        cellAct.action(nil)
        check(actionFired && cellAct.placement == .quickAction, "CellAction")

        let rtPlain = RichTextType.title.set("Coffee", symbol: "cup.and.saucer", color: .orange, iconProviders: [img], highlightRanges: nil, lineLimit: 1, priority: 1.0)
        let rtAttr = RichTextType.hours.set(attributed: AttributedString("Open"), symbol: nil, color: .green, iconProviders: nil, highlightRanges: nil, lineLimit: nil, priority: 0.5)
        check(rtPlain.text == "Coffee" && rtAttr.text == "Open", "RichTextType.set")

        let leadAcc = LeadingAccessoryViewModel(type: .symbol("star", .yellow))
        let trailAcc = TrailingAccessoryViewModel.more(actions: [cellAct], onMenuPresentationChanged: nil, customMenuContent: nil)
        let trailDir = TrailingAccessoryViewModel(type: .direction(label: "5 min"))
        let trailOff = TrailingAccessoryViewModel(type: .offline(0.5, .downloaded))
        let ctxAcc = ContextLineAccessoryViewModel(type: .inLibrary(items: [rtPlain]))
        let ctxShields = ContextLineAccessoryViewModel(type: .transitShields(Text("M1")))
        let botAcc = BottomAccessoryViewModel(type: .refinement(items: [(id: "r1", name: "Open Now")]))

        let cellID = UUID()
        let listVM = ListCellViewModel(
            id: cellID,
            imageProvider: img,
            imageOverlayProvider: nil,
            imagePlaceholder: composer,
            title: "Cafe",
            query: "coffee",
            richTextViews: [[rtPlain, rtAttr]],
            leadingAccessory: [leadAcc],
            trailingAccessory: [trailAcc, trailDir, trailOff],
            contextLineAccessory: [ctxAcc, ctxShields],
            bottomAccessory: botAcc,
            active: true,
            isSelected: false,
            leadingSwipeActions: [cellAct],
            trailingSwipeActions: [],
            menuActions: [cellAct],
            allowsFullSwipe: true
        )
        listVM.title = "Updated Cafe"
        listVM.contextLineAccessory.append(ContextLineAccessoryViewModel(type: .pinned(AttributedString("Pinned"))))
        check(listVM.id == cellID && listVM.title == "Updated Cafe" && listVM.contextLineAccessory.count == 3, "ListCellViewModel mutations")
        _ = SearchCell(.carousel, model: listVM, tapHandler: nil).body
        _ = LibraryCell(model: listVM).body
        _ = ProfileCell(model: listVM).body
        _ = NavigationCell(model: listVM, tapHandler: nil).body
        _ = RecentSearchCell(model: listVM, tapHandler: nil).body
        _ = DateCell(model: listVM, tapHandler: nil).body
        _ = PlaceCell(model: listVM, tapHandler: nil).body
        _ = GuideCell(.mediumImageLeft, model: listVM, tapHandler: nil).body
        _ = RouteCell(.small, model: listVM, tapHandler: nil).body

        // 3. Tiles, Grids, Tags, Bars, Headers, EmptyState, AudioPicker
        let pinned = SamplePinnedTile(id: "p1", pinnedTileImageProvider: img, isSuggestion: false, isSymbolImage: true, title: "Home", subtitle: nil)
        _ = PinnedTile(model: pinned, tapHandler: nil).body
        var nearbyVM = NearbyTileViewModel(id: "n1", title: "Food", imageProvider: img)
        nearbyVM.id = "n2"
        check(nearbyVM.id == "n2", "NearbyTileViewModel id setter")
        _ = NearbyTile(model: nearbyVM, tapHandler: nil).body
        _ = CityTile(model: CityTileViewModel(id: "c1", title: "Paris", subtitle: "France", imageProvider: img), tapHandler: {}).body
        _ = CategoryTile(model: CategoryTileViewModel(title: "Parks", subtitle: "12", imageProvider: img, colorGradient: (.green, .blue)), tapHandler: {}).body
        _ = LocationTile(model: LocationTileViewModel(id: UUID(), title: "Peak", subtitle: "Trail", imageProvider: img, colorGradient: nil), tapHandler: {}).body
        let guideVM = GuideTileViewModel(id: "g1", .publisher, title: "Top Eats", subtitle: "10 places", imageProvider: img, logoProvider: nil, photoFanView: PhotoFanViewModel(), placeholderColor: .gray)
        _ = GuideTile(model: guideVM, menuActions: [cellAct], tapHandler: {}).body

        let gbVM = GridButtonViewModel(id: "gb1", title: "Go", subtitle: nil, icon: "arrow.up", metrics: .nav, style: .primary, compact: false, color: .blue, progress: nil, leadingIcon: true, lineLimit: 1)
        gbVM.title = "Start"
        gbVM.style = .secondary
        gbVM.metrics = .large
        check(gbVM.title == "Start" && gbVM.style == .secondary && gbVM.metrics == .large, "GridButtonViewModel mutations")
        _ = GridButton(model: gbVM, tapHandler: {}).body

        var scrollIdx: Int? = 0
        let colBinding = Binding<Int?>(get: { scrollIdx }, set: { scrollIdx = $0 })
        _ = ColumnView(config: mhGuides, scrollIndex: colBinding) { idx in Text("\(idx)") }.body
        _ = ColumnView(config: guardedCol, scrollIndex: colBinding) { idx in Text("\(idx)") }.body
        _ = GridLayout(config: glNormal) { Text("A") }.body
        _ = GridButtonLayout(columns: 2) { Text("B") }.body
        _ = TagFlowLayout { Text("C") }.body

        let tagVM = TagViewModel(id: "t1", title: "Outdoor", isSelected: false, accessibilityIdentifier: "tag.outdoor")
        tagVM.isSelected.toggle()
        check(tagVM.id == "t1" && tagVM.isSelected, "TagViewModel id + isSelected modify")
        _ = TagView(model: tagVM, tapHandler: {}).body

        let subOpt = FilterBarOption.SubOption(id: "s1", displayImage: nil, displayName: AttributedString("Now"), isSelected: true)
        let fbOpt = FilterBarOption(id: "f1", systemImageName: "clock", displayName: "Hours", accessibilityIdentifier: nil, accessibilityLabel: nil, showDropdown: true, isSelected: true, subOptions: [subOpt])
        let fb = FilterBar(model: FilterBarViewModel(options: [fbOpt], accessibilityIdentifier: "fb"), allowGlass: true) { _, _ in }
        fb.resetScrollPosition()
        check(fbOpt.id == "f1", "FilterBarOption")

        let nbBtn = NearbyButtonViewModel(id: "nb1", title: "Gas", imageProvider: nil)
        check(nbBtn.id == "nb1", "NearbyButtonViewModel")
        _ = NearbyBar(model: NearbyBarViewModel(categories: [nbBtn], accessibilityIdentifier: nil)) { _ in }.body

        let abEdit = ActionBarItemViewModel(.edit)
        let abSort = ActionBarItemViewModel(.sort, disabled: false)
        let abDel = ActionBarItemViewModel(.delete, disabled: false)
        let abCancel = ActionBarItemViewModel(.cancel, disabled: false)
        let abDone = ActionBarItemViewModel(.done, disabled: false)
        let abGuide = ActionBarItemViewModel(.addToGuide, disabled: false)
        let abVM = ActionBarViewModel(leadingItems: [abEdit], centeredItems: [abSort], trailingItems: [abDel], leadingEditItems: [abCancel], centeredEditItems: [abDone], trailingEditItems: [abGuide], forceExpandedSearch: false)
        abVM.updateItems(with: [], disabled: true)
        check(!abEdit.disabled && !abSort.disabled && !abDel.disabled && !abCancel.disabled && !abDone.disabled && !abGuide.disabled, "ActionBarViewModel empty update no-op")
        abVM.updateItems(with: [.sort, .delete, .cancel, .done, .addToGuide], disabled: true)
        check(abEdit.type == .edit && !abEdit.disabled && abSort.disabled && abDel.disabled && abCancel.disabled && abDone.disabled && abGuide.disabled, "ActionBarViewModel disable all groups")
        abVM.updateItems(with: [.delete, .done], disabled: false)
        check(!abDel.disabled && !abDone.disabled && abCancel.disabled && abGuide.disabled, "ActionBarViewModel re-enable subset")

        let shVM = SectionHeaderViewModel(title: "Recent", subtitle: "Today", size: .large, symbol: nil, action: .clear("Clear", .init(onSelect: {})))
        _ = SectionHeader(model: shVM).body
        let esVM = EmptyStateViewModel(icon: .systemIcon("map"), title: "Empty", details: "No items", button: .init(systemImage: "plus", label: "Add", tapAction: {}))
        _ = EmptyStateView(model: esVM).body

        let ao1 = AudioPickerViewModel.AudioOption(name: "Loud", symbol: "speaker.wave.3", axID: "loud")
        let ao2 = AudioPickerViewModel.AudioOption(name: "Mute", symbol: "speaker.slash", axID: "mute")
        check(ao1 == ao1 && ao1 != ao2, "AudioOption Equatable")
        _ = AudioPickerView(model: AudioPickerViewModel(options: [ao1, ao2]), currentAudioOption: ao1) { _ in }.body

        // 4. Card headers, route planning, NavigationTray
        var btnCount = 0
        let doneBtn = CardButtonViewModel.done(tintColor: nil, enabled: true, axID: "done") { _ in btnCount += 1 }
        let closeBtn = CardButtonViewModel.close(tintColor: nil, enabled: true) { _ in btnCount += 1 }
        let shareBtn = CardButtonViewModel.share(tintColor: nil, enabled: true) { _ in btnCount += 1 }
        doneBtn.action(doneBtn)
        closeBtn.action(closeBtn)
        shareBtn.action(shareBtn)
        check(btnCount == 3 && doneBtn.title == "Done" && closeBtn.systemImageName == "xmark", "CardButtonViewModel factories")

        let headerText = CardHeaderTextViewModel(
            title: "Guide", titleAXID: .titleLabel, subtitle: "10 stops", subtitleAXID: .subtitleLabel,
            interactiveSubtitle: nil, interactiveSubtitleAXID: nil, alignment: .center,
            interactiveTitleTapHandler: nil, interactiveSubtitleTapHandler: {}
        )
        _ = LeadingCardHeader(
            viewModel: LeadingCardHeaderViewModel(title: "Spot", titleAXID: nil, subtitle: nil, interactiveSubtitle: nil, badgeText: "Top", size: .medium, leadingImageProvider: nil, leadingImagePlaceholder: nil, trailingButtons: [closeBtn]),
            interactiveSubtitleTapHandler: nil
        ).body
        let ornamentVM = CoverPhotoCardOrnamentViewModel(imageProvider: img, placeholderColor: nil, editing: false)
        _ = CoverPhotoCardOrnament(viewModel: ornamentVM, expansionProgress: 0.5).body
        check(CardHeaderExpansionState.Mini.rawValue < CardHeaderExpansionState.Docked.rawValue && CardHeaderExpansionState.Docked.rawValue < CardHeaderExpansionState.Expanded.rawValue, "CardHeaderExpansionState rawValues")
        _ = CenteredCardHeaderContent(
            viewModel: CenteredCardHeaderContentViewModel(textViewModel: headerText, size: .large, backgroundImageProvider: nil, backgroundImageStyle: .fadedBlurred, editing: false),
            expansionProgress: 1.0, editableTitle: nil, leadingButtonsWidthBinding: nil, trailingButtonsWidthBinding: nil,
            ornamentViewVisibilityRange: (min: .Docked, max: .Expanded), submitHandler: {}, ornamentViewBuilder: { EmptyView() }
        ).body
        _ = CenteredCardHeaderNavigation(
            viewModel: CenteredCardHeaderNavigationViewModel(textViewModel: headerText, visible: true, leadingButtons: [], trailingButtons: [doneBtn], size: .medium),
            leadingButtonsWidthBinding: nil, trailingButtonsWidthBinding: nil
        ).body

        let adv1 = AdvisoryViewModel(image: img, text: "Tolls", showMoreButton: true, interactionEnabled: true)
        let advSame = AdvisoryViewModel(image: img, text: "Tolls", showMoreButton: true, interactionEnabled: true)
        let advDiffImg = AdvisoryViewModel(image: nil, text: "Tolls", showMoreButton: true, interactionEnabled: true)
        let advDiffText = AdvisoryViewModel(image: img, text: "Ferries", showMoreButton: true, interactionEnabled: true)
        let advDiffMore = AdvisoryViewModel(image: img, text: "Tolls", showMoreButton: false, interactionEnabled: true)
        let advDiffInter = AdvisoryViewModel(image: img, text: "Tolls", showMoreButton: true, interactionEnabled: false)
        check(adv1 == advSame && adv1 != advDiffImg && adv1 != advDiffText && adv1 != advDiffMore && adv1 != advDiffInter, "AdvisoryViewModel Equatable single-field checks")
        let mp = MultiPartLabelViewModel([AttributedString("15 min")], [AttributedString("5 mi")])
        let rpVM = RoutePlanningCellViewModel(routeIdentifier: UUID(), primaryText: mp, secondaryText: nil, tertiaryText: nil, primaryActionStyle: .go, isHighlighted: true, showPreviewRouteButton: true, advisories: [adv1])
        _ = RoutePlanningCell(viewModel: rpVM, isCarPlay: false, useCompactLayout: false, accessoryView: { EmptyView() }, accessoryViewUnavailableWidth: nil, tapHandler: nil, primaryActionTapHandler: nil, previewRouteButtonTapHandler: {}, advisoryTapHandler: nil).body
        _ = CustomRouteCell(viewModel: CustomRouteCellViewModel(primaryText: "Trail", secondaryText: "3 km"), useCompactLayout: false, tapHandler: nil, useUIKitSizingForLabels: false).body

        let sharedVM = SharedTripCellViewModel(state: .notSharing, imageProvider: img, appIconProvider: img, title: "Alex", sharingSubtitle: nil, handleSubtitle: "a@example.com", stopSubtitle: "Stop", trailingLabel: nil)
        sharedVM.state = .sharing
        sharedVM.title = "Alex B"
        check(sharedVM.state == .sharing && sharedVM.title == "Alex B", "SharedTripCellViewModel mutations")

        let eta = NavigationTray.MetricSection(unit: "PM", value: "4:15", unitAccessibilityLabel: "PM")
        let time = NavigationTray.MetricSection(unit: "min", value: "12", unitAccessibilityLabel: "minutes")
        let dist = NavigationTray.MetricSection(unit: "mi", value: "5.2", unitAccessibilityLabel: "miles")
        eta.value = "4:20"
        let metricsVM = NavigationTray.MetricsViewModel(state: .eta, eta: eta, time: time, distance: dist, disableAnimations: false, navigationTrayHasAccessories: true, expansionProgress: 0.25)
        metricsVM.state = .rerouting
        metricsVM.expansionProgress = 0.75
        check(metricsVM.eta.value == "4:20" && metricsVM.state == .rerouting && metricsVM.expansionProgress == 0.75, "NavigationTray.MetricsViewModel")
        _ = NavigationTray.Metrics(model: metricsVM).body

        let evAcc = NavigationTray.AccessoryItemViewModel(title: "EV", shortTitle: "EV")
        let waldo = NavigationTray.AccessoryWaldoViewModel(sharedTripCell: sharedVM, footer: "Sharing ETA")
        let accVM = NavigationTray.AccessoriesViewModel(evAccessory: evAcc, sharedTripAccessory: nil, sharedTripAccessoryState: .hint, sharedTripWaldo: waldo, expansionProgress: 0.5)
        accVM.sharedTripAccessoryState = .sharing
        check(accVM.sharedTripWaldo?.sharedTripCell.title == "Alex B" && accVM.sharedTripAccessoryState == .sharing, "NavigationTray.AccessoriesViewModel")
        _ = NavigationTray.Accessories(model: accVM) { _, _ in }.body

        // 5. UIMutableTraits round-trip, EnvironmentValues, View extensions
        var traitDefault = true
        let traitsTrue = UITraitCollection().modifyingTraits { mutable in
            traitDefault = mutable.shouldShowActionBar
            mutable.shouldShowActionBar = true
        }
        var traitReadTrue = false
        let traitsFalse = traitsTrue.modifyingTraits { mutable in
            traitReadTrue = mutable.shouldShowActionBar
            mutable.shouldShowActionBar = false
        }
        var traitReadFalse = true
        _ = traitsFalse.modifyingTraits { mutable in
            traitReadFalse = mutable.shouldShowActionBar
        }
        check(!traitDefault && traitReadTrue && !traitReadFalse, "UIMutableTraits.shouldShowActionBar round-trip")
        var env = EnvironmentValues()
        check(!env.shouldShowActionBar, "EnvironmentValues.shouldShowActionBar default")
        env.shouldShowActionBar = true
        var tappedAccessory: AccessoryType?
        env.listCellAccessoryTapHandler = { tappedAccessory = $0 }
        env.listCellAccessoryTapHandler(.refinement(id: "open"))
        check(env.shouldShowActionBar && tappedAccessory == .refinement(id: "open"), "EnvironmentValues extensions")

        _ = Text("Map").mapsDesignAXContainer(withID: .view("map"))
        _ = Text("Map").mapsDesignAXCombinedContainer(withID: .cell("row"))
        _ = Text("Map").mapsDesignAXID(.titleLabel)
        _ = Text("Map").insetGroupedSectionBackground(cornerRadius: 12)
        _ = Text("Map").actionBar(abVM) { _, _ in }

        // 6. Direct dladdr + dlsym image-ownership verification on MapsDesign
        let keySymbols = [
            "$s10MapsDesign0aB19AccessibilityStringOMa",
            "$s10MapsDesign0aB5ImageV7SwiftUI4ViewAAMc",
            "$s10MapsDesign13AccessoryTypeO10refinementyACSS_tcACmFWC",
            "$s10MapsDesign13AccessoryTypeO5imageyACSS_tcACmFWC",
            "$s10MapsDesign24BottomAccessoryViewModelV0cD4TypeO10refinementyAESaySS2id_SS4nametG_tcAEmFWC",
            "$s10MapsDesign26TrailingAccessoryViewModelV0cD4TypeO6selectyAESb_tcAEmFWC",
            "$s10MapsDesign29ContextLineAccessoryViewModelV0cdE4TypeO11containmentyAESayAA08RichTextfG0VG_tcAEmFWC",
            "$s10MapsDesign17ListCellProvidingMp",
            "$s10MapsDesign17ListCellViewModelCAA0cD9ProvidingAAMc",
            "$s10MapsDesign14NavigationTrayV16MetricsViewModelCMa",
            "$s10MapsDesign14NavigationTrayV20AccessoriesViewModelCMa",
            "$s5UIKit15UIMutableTraitsP10MapsDesignE19shouldShowActionBarSbvs",
            "$s7SwiftUI17EnvironmentValuesV10MapsDesignE19shouldShowActionBarSbvg",
            "$s7SwiftUI4ViewP10MapsDesignE04mapsE4AXIDyAA15ModifiedContentVyxAA31AccessibilityAttachmentModifierVGAD0deJ6StringOF",
            "$sSo7UIImageC10MapsDesign14ImageProvidingACMc",
            "$sxSg10MapsDesign14ImageProvidingABSo7UIImageCRbzlMc",
        ]
        var info = Dl_info()
        let firstAddr = dlsym(UnsafeMutableRawPointer(bitPattern: -2), keySymbols[0])
        var handle: UnsafeMutableRawPointer? = nil
        if let addr = firstAddr, dladdr(addr, &info) != 0, let fname = info.dli_fname {
            let path = String(cString: fname)
            let ok = path.hasSuffix("/MapsDesign.framework/Versions/A/MapsDesign") || path.hasSuffix("/MapsDesign.framework/MapsDesign")
            check(ok, "resolved image is MapsDesign (\(path))")
            if ok { handle = dlopen(fname, RTLD_NOLOAD | RTLD_LAZY) }
        }
        check(handle != nil, "MapsDesign framework image loaded")
        if let h = handle {
            defer { dlclose(h) }
            for sym in keySymbols {
                let symAddr = dlsym(h, sym)
                var symInfo = Dl_info()
                check(symAddr != nil && dladdr(symAddr, &symInfo) != 0 && symInfo.dli_fbase == info.dli_fbase, "symbol in MapsDesign: \(sym)")
            }
            check(dlsym(h, "__darling_mapsdesign_placeholder") == nil, "placeholder symbol hidden at runtime")
        }

        if failed == 0 {
            print("PASS: mapsdesign_api (\(passed)/\(passed) checks)")
        } else {
            print("FAIL: mapsdesign_api (\(passed) passed, \(failed) failed)")
            exit(1)
        }
    }
}
