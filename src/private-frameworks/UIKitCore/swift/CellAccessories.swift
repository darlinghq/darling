// Copyright (C) 2026 Lubos Dolezel
//
// This file is part of Darling. Darling is free software under the GNU General Public License, version 3 or later.
//
// The accessories of list cells, translated to the Objective-C accessory objects.

import Foundation
import ObjectiveC

public struct UICellAccessory {
    public typealias ActionHandler = () -> Void
    public typealias MenuSelectedElementDidChangeHandler = (UIMenu) -> Void

    public enum DisplayedState { case always, whenEditing, whenNotEditing }
    public enum LayoutDimension { case actual, standard, custom(CGFloat) }

    public struct DisclosureIndicatorOptions {

        public var isHidden: Bool
        public var reservedLayoutWidth: LayoutDimension
        public var tintColor: UIColor?
        public init(isHidden: Bool? = nil, reservedLayoutWidth: LayoutDimension? = nil, tintColor: UIColor? = nil) {
            self.isHidden = isHidden ?? false
            self.reservedLayoutWidth = reservedLayoutWidth ?? .standard
            self.tintColor = tintColor

        }
    }

    public struct DetailOptions {

        public var isHidden: Bool
        public var reservedLayoutWidth: LayoutDimension
        public var tintColor: UIColor?
        public init(isHidden: Bool? = nil, reservedLayoutWidth: LayoutDimension? = nil, tintColor: UIColor? = nil) {
            self.isHidden = isHidden ?? false
            self.reservedLayoutWidth = reservedLayoutWidth ?? .standard
            self.tintColor = tintColor

        }
    }

    public struct CheckmarkOptions {

        public var isHidden: Bool
        public var reservedLayoutWidth: LayoutDimension
        public var tintColor: UIColor?
        public init(isHidden: Bool? = nil, reservedLayoutWidth: LayoutDimension? = nil, tintColor: UIColor? = nil) {
            self.isHidden = isHidden ?? false
            self.reservedLayoutWidth = reservedLayoutWidth ?? .standard
            self.tintColor = tintColor

        }
    }

    public struct DeleteOptions {
        public var backgroundColor: UIColor?
        public var isHidden: Bool
        public var reservedLayoutWidth: LayoutDimension
        public var tintColor: UIColor?
        public init(isHidden: Bool? = nil, reservedLayoutWidth: LayoutDimension? = nil, tintColor: UIColor? = nil, backgroundColor: UIColor? = nil) {
            self.isHidden = isHidden ?? false
            self.reservedLayoutWidth = reservedLayoutWidth ?? .standard
            self.tintColor = tintColor
            self.backgroundColor = backgroundColor
        }
    }

    public struct InsertOptions {
        public var backgroundColor: UIColor?
        public var isHidden: Bool
        public var reservedLayoutWidth: LayoutDimension
        public var tintColor: UIColor?
        public init(isHidden: Bool? = nil, reservedLayoutWidth: LayoutDimension? = nil, tintColor: UIColor? = nil, backgroundColor: UIColor? = nil) {
            self.isHidden = isHidden ?? false
            self.reservedLayoutWidth = reservedLayoutWidth ?? .standard
            self.tintColor = tintColor
            self.backgroundColor = backgroundColor
        }
    }

    public struct ReorderOptions {
        public var showsVerticalSeparator: Bool
        public var isHidden: Bool
        public var reservedLayoutWidth: LayoutDimension
        public var tintColor: UIColor?
        public init(isHidden: Bool? = nil, reservedLayoutWidth: LayoutDimension? = nil, tintColor: UIColor? = nil, showsVerticalSeparator: Bool? = nil) {
            self.isHidden = isHidden ?? false
            self.reservedLayoutWidth = reservedLayoutWidth ?? .standard
            self.tintColor = tintColor
            self.showsVerticalSeparator = showsVerticalSeparator ?? true
        }
    }

    public struct MultiselectOptions {
        public var backgroundColor: UIColor?
        public var isHidden: Bool
        public var reservedLayoutWidth: LayoutDimension
        public var tintColor: UIColor?
        public init(isHidden: Bool? = nil, reservedLayoutWidth: LayoutDimension? = nil, tintColor: UIColor? = nil, backgroundColor: UIColor? = nil) {
            self.isHidden = isHidden ?? false
            self.reservedLayoutWidth = reservedLayoutWidth ?? .standard
            self.tintColor = tintColor
            self.backgroundColor = backgroundColor
        }
    }

    public struct PopUpMenuOptions {

        public var isHidden: Bool
        public var reservedLayoutWidth: LayoutDimension
        public var tintColor: UIColor?
        public init(isHidden: Bool? = nil, reservedLayoutWidth: LayoutDimension? = nil, tintColor: UIColor? = nil) {
            self.isHidden = isHidden ?? false
            self.reservedLayoutWidth = reservedLayoutWidth ?? .standard
            self.tintColor = tintColor

        }
    }

    public struct LabelOptions {
        public var font: UIFont
        public var adjustsFontForContentSizeCategory: Bool
        public var isHidden: Bool
        public var reservedLayoutWidth: LayoutDimension
        public var tintColor: UIColor?
        public init(isHidden: Bool? = nil, reservedLayoutWidth: LayoutDimension? = nil, tintColor: UIColor? = nil, font: UIFont? = nil, adjustsFontForContentSizeCategory: Bool? = nil) {
            self.isHidden = isHidden ?? false
            self.reservedLayoutWidth = reservedLayoutWidth ?? .standard
            self.tintColor = tintColor
            self.font = font ?? UIFont.systemFont(ofSize: 17)
            self.adjustsFontForContentSizeCategory = adjustsFontForContentSizeCategory ?? true
        }
    }

    public struct OutlineDisclosureOptions {
        public enum Style { case automatic, header, cell }
        public var style: Style
        public var isHidden: Bool
        public var reservedLayoutWidth: LayoutDimension
        public var tintColor: UIColor?
        public init(style: Style? = nil, isHidden: Bool? = nil, reservedLayoutWidth: LayoutDimension? = nil, tintColor: UIColor? = nil) {
            self.isHidden = isHidden ?? false
            self.reservedLayoutWidth = reservedLayoutWidth ?? .standard
            self.tintColor = tintColor
            self.style = style ?? .automatic
        }
    }

    public enum Placement {
        public typealias Position = (_ accessories: [UICellAccessory]) -> Int
        public static func position(before accessory: UICellAccessory) -> Position {
            let type = accessory.accessoryType
            return { $0.firstIndex { $0.accessoryType == type } ?? $0.count }
        }
        public static func position(after accessory: UICellAccessory) -> Position {
            let type = accessory.accessoryType
            return { $0.firstIndex { $0.accessoryType == type }.map { $0 + 1 } ?? $0.count }
        }
        case leading(displayed: DisplayedState = .always, at: Position = { $0.count })
        case trailing(displayed: DisplayedState = .always, at: Position = { _ in 0 })
    }

    public struct CustomViewConfiguration {
        public let customView: UIView
        public let placement: Placement
        public var isHidden: Bool
        public var reservedLayoutWidth: LayoutDimension
        public var tintColor: UIColor?
        public var maintainsFixedSize: Bool
        public init(customView: UIView, placement: Placement, isHidden: Bool? = nil,
                    reservedLayoutWidth: LayoutDimension? = nil, tintColor: UIColor? = nil, maintainsFixedSize: Bool? = nil) {
            self.customView = customView
            self.placement = placement
            self.isHidden = isHidden ?? false
            self.reservedLayoutWidth = reservedLayoutWidth ?? .actual
            self.tintColor = tintColor
            self.maintainsFixedSize = maintainsFixedSize ?? false
        }
    }

    public enum AccessoryType: Hashable {
        case disclosureIndicator, outlineDisclosure, checkmark, delete, insert, reorder, multiselect, label
        case customView(UIView)
        case detail, popUpMenu
    }

    public let accessoryType: AccessoryType
    let displayed: DisplayedState
    let hidden: Bool
    let tint: UIColor?
    var text: String?
    var actionHandler: ActionHandler?
    var placement: UICellAccessoryPlacement = .trailing

    private init(_ type: AccessoryType, _ displayed: DisplayedState, _ hidden: Bool, _ tint: UIColor?) {
        accessoryType = type
        self.displayed = displayed
        self.hidden = hidden
        self.tint = tint
    }

    public static func disclosureIndicator(displayed: DisplayedState = .always,
                                           options: DisclosureIndicatorOptions = DisclosureIndicatorOptions()) -> UICellAccessory {
        return .init(.disclosureIndicator, displayed, options.isHidden, options.tintColor)
    }

    public static func detail(displayed: DisplayedState = .always, options: DetailOptions = DetailOptions(),
                              actionHandler: ActionHandler? = nil) -> UICellAccessory {
        var result = UICellAccessory(.detail, displayed, options.isHidden, options.tintColor)
        result.actionHandler = actionHandler
        return result
    }

    public static func checkmark(displayed: DisplayedState = .always,
                                 options: CheckmarkOptions = CheckmarkOptions()) -> UICellAccessory {
        return .init(.checkmark, displayed, options.isHidden, options.tintColor)
    }

    public static func delete(displayed: DisplayedState = .whenEditing, options: DeleteOptions = DeleteOptions(),
                              actionHandler: ActionHandler? = nil) -> UICellAccessory {
        var result = UICellAccessory(.delete, displayed, options.isHidden, options.tintColor)
        result.actionHandler = actionHandler
        result.placement = .leading
        return result
    }

    public static func insert(displayed: DisplayedState = .whenEditing, options: InsertOptions = InsertOptions(),
                              actionHandler: ActionHandler? = nil) -> UICellAccessory {
        var result = UICellAccessory(.insert, displayed, options.isHidden, options.tintColor)
        result.actionHandler = actionHandler
        result.placement = .leading
        return result
    }

    public static func reorder(displayed: DisplayedState = .whenEditing,
                               options: ReorderOptions = ReorderOptions()) -> UICellAccessory {
        return .init(.reorder, displayed, options.isHidden, options.tintColor)
    }

    public static func multiselect(displayed: DisplayedState = .whenEditing,
                                   options: MultiselectOptions = MultiselectOptions()) -> UICellAccessory {
        var result = UICellAccessory(.multiselect, displayed, options.isHidden, options.tintColor)
        result.placement = .leading
        return result
    }

    public static func outlineDisclosure(displayed: DisplayedState = .always,
                                         options: OutlineDisclosureOptions = OutlineDisclosureOptions(),
                                         actionHandler: ActionHandler? = nil) -> UICellAccessory {
        var result = UICellAccessory(.outlineDisclosure, displayed, options.isHidden, options.tintColor)
        result.actionHandler = actionHandler
        return result
    }

    public static func popUpMenu(_ menu: UIMenu, displayed: DisplayedState = .always,
                                 options: PopUpMenuOptions = PopUpMenuOptions(),
                                 selectedElementDidChangeHandler: MenuSelectedElementDidChangeHandler? = nil) -> UICellAccessory {
        return .init(.popUpMenu, displayed, options.isHidden, options.tintColor)
    }

    public static func label(text: String, displayed: DisplayedState = .always,
                             options: LabelOptions = LabelOptions()) -> UICellAccessory {
        var result = UICellAccessory(.label, displayed, options.isHidden, options.tintColor)
        result.text = text
        return result
    }

    public static func customView(configuration: CustomViewConfiguration) -> UICellAccessory {
        let displayed: DisplayedState
        let side: UICellAccessoryPlacement
        switch configuration.placement {
        case .leading(let state, _): displayed = state; side = .leading
        case .trailing(let state, _): displayed = state; side = .trailing
        }
        var result = UICellAccessory(.customView(configuration.customView), displayed, configuration.isHidden,
                                     configuration.tintColor)
        result.placement = side
        return result
    }

    var _objc: __UICellAccessory {
        let object: __UICellAccessory
        switch accessoryType {
        case .disclosureIndicator, .outlineDisclosure, .detail: object = __UICellAccessoryDisclosureIndicator()
        case .checkmark: object = __UICellAccessoryCheckmark()
        case .customView(let view): object = __UICellAccessoryCustomView(customView: view, placement: placement)
        case .label:
            let label = UILabel()
            label.text = text
            label.sizeToFit()
            object = __UICellAccessoryCustomView(customView: label, placement: placement)
        case .delete, .insert, .reorder, .multiselect, .popUpMenu:
            object = __UICellAccessory()
        }
        object.isHidden = hidden || displayed == .whenEditing
        object.tintColor = tint
        return object
    }
}

private var accessoriesKey: UInt8 = 0

extension UICollectionViewListCell {
    public var accessories: [UICellAccessory] {
        get { return _associated(&accessoriesKey, [UICellAccessory].self) ?? [] }
        set {
            _associate(&accessoriesKey, newValue)
            __accessories = newValue.map { $0._objc }
        }
    }
}
