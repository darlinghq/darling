#ifndef DARLING_UIKIT_COMPOSITIONAL_LAYOUT_H
#define DARLING_UIKIT_COMPOSITIONAL_LAYOUT_H

/* The NSCollectionLayout* classes live in CollectionViewCore and are re-exported
 * by AppKit; forward to AppKit's header so UIKit and AppKit share one definition. */
#import <AppKit/NSCollectionViewCompositionalLayout.h>
#import <UIKit/UICollectionView.h>

NS_ASSUME_NONNULL_BEGIN

typedef NS_ENUM(NSInteger, UIContentInsetsReference) {
	UIContentInsetsReferenceAutomatic,
	UIContentInsetsReferenceNone,
	UIContentInsetsReferenceSafeArea,
	UIContentInsetsReferenceLayoutMargins,
	UIContentInsetsReferenceReadableContent,
};

typedef NS_ENUM(NSInteger, UICollectionLayoutSectionOrthogonalScrollingBounce) {
	UICollectionLayoutSectionOrthogonalScrollingBounceAutomatic,
	UICollectionLayoutSectionOrthogonalScrollingBounceAlways,
	UICollectionLayoutSectionOrthogonalScrollingBounceNever,
};

typedef CGFloat UICollectionLayoutSectionOrthogonalScrollingDecelerationRate NS_TYPED_ENUM;
UIKIT_EXTERN const UICollectionLayoutSectionOrthogonalScrollingDecelerationRate UICollectionLayoutSectionOrthogonalScrollingDecelerationRateAutomatic;
UIKIT_EXTERN const UICollectionLayoutSectionOrthogonalScrollingDecelerationRate UICollectionLayoutSectionOrthogonalScrollingDecelerationRateNormal;
UIKIT_EXTERN const UICollectionLayoutSectionOrthogonalScrollingDecelerationRate UICollectionLayoutSectionOrthogonalScrollingDecelerationRateFast;

@interface UICollectionLayoutSectionOrthogonalScrollingProperties : NSObject <NSCopying>
@property (nonatomic) UICollectionLayoutSectionOrthogonalScrollingDecelerationRate decelerationRate;
@property (nonatomic) UICollectionLayoutSectionOrthogonalScrollingBounce bounce;
@end

@interface NSCollectionLayoutSection (UIKitInsets)
@property (nonatomic) UIContentInsetsReference contentInsetsReference;
@property (nonatomic) UIContentInsetsReference supplementaryContentInsetsReference;
@property (nonatomic, readonly) UICollectionLayoutSectionOrthogonalScrollingProperties *orthogonalScrollingProperties;
@end

typedef NSCollectionLayoutSection * _Nullable (^UICollectionViewCompositionalLayoutSectionProvider)(NSInteger section, id<NSCollectionLayoutEnvironment> layoutEnvironment);

@interface UICollectionViewCompositionalLayoutConfiguration : NSObject <NSCopying>
@property (nonatomic) UICollectionViewScrollDirection scrollDirection;
@property (nonatomic) CGFloat interSectionSpacing;
@property (nonatomic) UIContentInsetsReference contentInsetsReference;
@property (nonatomic, copy) NSArray<NSCollectionLayoutBoundarySupplementaryItem *> *boundarySupplementaryItems;
@end

@interface UICollectionViewCompositionalLayout : UICollectionViewLayout
- (instancetype)initWithSection:(NSCollectionLayoutSection *)section;
- (instancetype)initWithSection:(NSCollectionLayoutSection *)section configuration:(UICollectionViewCompositionalLayoutConfiguration *)configuration;
- (instancetype)initWithSectionProvider:(UICollectionViewCompositionalLayoutSectionProvider)sectionProvider;
- (instancetype)initWithSectionProvider:(UICollectionViewCompositionalLayoutSectionProvider)sectionProvider configuration:(UICollectionViewCompositionalLayoutConfiguration *)configuration;
- (instancetype)init NS_UNAVAILABLE;
@property (nonatomic, copy) UICollectionViewCompositionalLayoutConfiguration *configuration;
@end

NS_ASSUME_NONNULL_END

#endif
