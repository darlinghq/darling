#ifndef DARLING_UIKIT_COMPOSITIONAL_LAYOUT_H
#define DARLING_UIKIT_COMPOSITIONAL_LAYOUT_H

/* The NSCollectionLayout* classes live in CollectionViewCore and are re-exported
 * by AppKit; forward to AppKit's header so UIKit and AppKit share one definition. */
#import <AppKit/NSCollectionViewCompositionalLayout.h>
#import <UIKit/UICollectionView.h>

NS_ASSUME_NONNULL_BEGIN

typedef NSCollectionLayoutSection * _Nullable (^UICollectionViewCompositionalLayoutSectionProvider)(NSInteger section, id<NSCollectionLayoutEnvironment> layoutEnvironment);

@interface UICollectionViewCompositionalLayoutConfiguration : NSObject <NSCopying>
@property (nonatomic) UICollectionViewScrollDirection scrollDirection;
@property (nonatomic) CGFloat interSectionSpacing;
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
