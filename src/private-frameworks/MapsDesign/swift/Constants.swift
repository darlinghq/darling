// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import CoreGraphics
import Foundation
import SwiftUI
import UIKit

public struct ColumnViewConfig: Equatable, Sendable {
    public let itemCount: Int
    public let columnCount: Int
    public let span: Int
    public let aspectRatio: CGSize?
    public let padding: CGFloat
    public let gutter: CGFloat

    public init(
        itemCount: Int,
        columnCount: Int,
        span: Int,
        aspectRatio: CGSize?,
        padding: CGFloat,
        gutter: CGFloat
    ) {
        self.itemCount = max(0, itemCount)
        self.columnCount = max(1, columnCount)
        self.span = max(1, span)
        self.aspectRatio = aspectRatio
        self.padding = padding.isFinite ? max(0, padding) : 0
        self.gutter = gutter.isFinite ? max(0, gutter) : 0
    }
}

public struct GridLayoutConfig: Equatable, Sendable {
    public let itemCount: Int
    public let columnCount: Int
    public let gutter: CGFloat
    public let padding: CGFloat

    public init(
        itemCount: Int,
        columnCount: Int,
        gutter: CGFloat = MapsDesignConstants.Spacing.gridHorizontalGutter,
        padding: CGFloat = MapsDesignConstants.Spacing.gridHorizontalPadding
    ) {
        self.itemCount = max(0, itemCount)
        self.columnCount = max(1, columnCount)
        self.gutter = gutter.isFinite ? max(0, gutter) : 0
        self.padding = padding.isFinite ? max(0, padding) : 0
    }
}

public enum MapsDesignConstants {
    public enum ColumnViews {
        public enum ContainerSize: Equatable, Hashable, Sendable {
            case compact
            case regular
        }

        public static func containerSize(for width: CGFloat) -> ContainerSize {
            (width.isFinite && width >= 600) ? .regular : .compact
        }

        private static func makeConfig(
            itemCount: Int,
            containerSize: ContainerSize,
            compactColumns: Int,
            regularColumns: Int,
            aspectRatio: CGSize? = nil
        ) -> ColumnViewConfig {
            let cols = containerSize == .regular ? regularColumns : compactColumns
            return ColumnViewConfig(
                itemCount: itemCount,
                columnCount: cols,
                span: 1,
                aspectRatio: aspectRatio,
                padding: Spacing.gridHorizontalPadding,
                gutter: Spacing.gridHorizontalGutter
            )
        }

        public struct MapsHome {
            public static func userGuidesColumnViewConfig(
                itemCount: Int,
                containerSize: ContainerSize
            ) -> ColumnViewConfig {
                makeConfig(itemCount: itemCount, containerSize: containerSize, compactColumns: 2, regularColumns: 3)
            }

            public static func pinnedItemsColumnViewConfig(
                itemCount: Int,
                containerSize: ContainerSize
            ) -> ColumnViewConfig {
                makeConfig(itemCount: itemCount, containerSize: containerSize, compactColumns: 4, regularColumns: 6)
            }

            public static func exploreGuidesColumnViewConfig(
                itemCount: Int,
                containerSize: ContainerSize
            ) -> ColumnViewConfig {
                makeConfig(itemCount: itemCount, containerSize: containerSize, compactColumns: 2, regularColumns: 3)
            }

            public static func pinnedColumnViewConfig(
                itemCount: Int,
                containerSize: ContainerSize
            ) -> ColumnViewConfig {
                makeConfig(itemCount: itemCount, containerSize: containerSize, compactColumns: 4, regularColumns: 6)
            }

            public static func recentsColumnViewConfig(
                itemCount: Int,
                containerSize: ContainerSize
            ) -> ColumnViewConfig {
                makeConfig(itemCount: itemCount, containerSize: containerSize, compactColumns: 1, regularColumns: 2)
            }
        }

        public struct SearchHome {
            public static func cityGuidesColumnViewConfig(
                itemCount: Int,
                containerSize: ContainerSize
            ) -> ColumnViewConfig {
                makeConfig(itemCount: itemCount, containerSize: containerSize, compactColumns: 2, regularColumns: 3)
            }

            public static func findNearbyColumnViewConfig(
                itemCount: Int,
                containerSize: ContainerSize
            ) -> ColumnViewConfig {
                makeConfig(itemCount: itemCount, containerSize: containerSize, compactColumns: 3, regularColumns: 5)
            }

            public static func exploreGuidesColumnViewConfig(
                itemCount: Int,
                containerSize: ContainerSize
            ) -> ColumnViewConfig {
                makeConfig(itemCount: itemCount, containerSize: containerSize, compactColumns: 2, regularColumns: 3)
            }

            public static func suggestedPlacesColumnViewConfig(
                itemCount: Int,
                containerSize: ContainerSize
            ) -> ColumnViewConfig {
                makeConfig(itemCount: itemCount, containerSize: containerSize, compactColumns: 1, regularColumns: 2)
            }
        }
    }

    public struct GridLayouts {
        private static func columns(for dynamicType: DynamicTypeSize, defaultCols: Int) -> Int {
            dynamicType.isAccessibilitySize ? max(1, defaultCols - 1) : defaultCols
        }

        public static func visitedPlacesLocationsGridLayoutConfig(
            count: Int,
            dynamicType: DynamicTypeSize
        ) -> GridLayoutConfig {
            GridLayoutConfig(itemCount: count, columnCount: columns(for: dynamicType, defaultCols: 2))
        }

        public static func visitedPlacesByCategoryGridLayoutConfig(
            count: Int,
            dynamicType: DynamicTypeSize
        ) -> GridLayoutConfig {
            GridLayoutConfig(itemCount: count, columnCount: columns(for: dynamicType, defaultCols: 2))
        }

        public static func visitedPlacesCategoriesGridLayoutConfig(
            count: Int,
            dynamicType: DynamicTypeSize
        ) -> GridLayoutConfig {
            GridLayoutConfig(itemCount: count, columnCount: columns(for: dynamicType, defaultCols: 2))
        }

        public static func visitedPlacesCurrentYearGridLayoutConfig(count: Int) -> GridLayoutConfig {
            GridLayoutConfig(itemCount: count, columnCount: 2)
        }

        public static func visitedPlacesPreviousYearGridLayoutConfig(count: Int) -> GridLayoutConfig {
            GridLayoutConfig(itemCount: count, columnCount: 2)
        }
    }

    public enum Image {
        public struct VisitedPlaces {
            public static var cityPlaceholder: String { "building.2" }
            public static var monthYearPlaceholder: String { "calendar" }
        }

        public struct Guides {
            public static var guidePlaceholder: String { "map" }
            public static var favorites: String { "heart.fill" }
        }
    }

    public struct Sizes {
        public static func cardButtonHeight() -> CGFloat { 36 }
        public static var userProfileImageSize: CGSize { CGSize(width: 36, height: 36) }
    }

    public enum Colors {
        public static func defaultButtonTintColor() -> UIColor { .systemBlue }
    }

    public struct Spacing {
        public static var discreetListRowSpacing: CGFloat { 8 }
        public static var cardHeaderInterButtonSpacing: CGFloat { 8 }
        public static var listTopPadding: CGFloat { 12 }
        public static var cardHeaderTopPadding: CGFloat { 16 }
        public static var gridHorizontalGutter: CGFloat { 12 }
        public static var gridHorizontalPadding: CGFloat { 16 }
        public static var textHorizontalPadding: CGFloat { 16 }
        public static var contentHorizontalPadding: CGFloat { 16 }
        public static var cardHeaderHorizontalControlPadding: CGFloat { 12 }
    }
}
