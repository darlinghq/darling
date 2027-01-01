/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Compositional layout groups that repeat a subitem (each instance keeps its
 * own size) and dimensions uniform across siblings (the largest preferred size
 * of a group's items).  The frames were observed on macOS 26.7.3 (Mac
 * Catalyst), where this passes too.  Needs a display.
 */
#import <UIKit/UIKit.h>
#include <math.h>
#include <stdio.h>
static int failures;
@interface Cell : UICollectionViewCell @end
@implementation Cell
- (UICollectionViewLayoutAttributes *)preferredLayoutAttributesFittingAttributes:(UICollectionViewLayoutAttributes *)a {
    UICollectionViewLayoutAttributes *r = [a copy];
    CGRect f = r.frame; f.size.height = 20 + 10 * (a.indexPath.item % 4); r.frame = f; return r; }
@end
@interface Src : NSObject <UICollectionViewDataSource> @property NSInteger n; @end
@implementation Src
- (NSInteger)collectionView:(UICollectionView *)v numberOfItemsInSection:(NSInteger)s { return self.n; }
- (UICollectionViewCell *)collectionView:(UICollectionView *)v cellForItemAtIndexPath:(NSIndexPath *)p {
    return [v dequeueReusableCellWithReuseIdentifier:@"c" forIndexPath:p]; }
@end
#define D NSCollectionLayoutDimension
static void run(const char *name, NSCollectionLayoutGroup *group, NSInteger n, const CGRect *expected) {
    NSCollectionLayoutSection *sec = [NSCollectionLayoutSection sectionWithGroup:group];
    UICollectionViewCompositionalLayout *l = [[UICollectionViewCompositionalLayout alloc] initWithSection:sec];
    UICollectionView *v = [[UICollectionView alloc] initWithFrame:CGRectMake(0,0,400,600) collectionViewLayout:l];
    Src *s = [Src new]; s.n = n; v.dataSource = s; [v registerClass:[Cell class] forCellWithReuseIdentifier:@"c"];
    [v reloadData]; [v layoutIfNeeded]; [v setNeedsLayout]; [v layoutIfNeeded];
    if (group.subitems.count != 1) { printf("FAIL %s subitems\n", name); failures++; }
    for (NSInteger i = 0; i < n; i++) {
        CGRect f = [l layoutAttributesForItemAtIndexPath:[NSIndexPath indexPathForItem:i inSection:0]].frame, e = expected[i];
        if (fabs(f.origin.x - e.origin.x) > 0.6 || fabs(f.origin.y - e.origin.y) > 0.6
            || fabs(f.size.width - e.size.width) > 0.6 || fabs(f.size.height - e.size.height) > 0.6) {
            printf("FAIL %s item %ld: %g,%g %gx%g\n", name, (long)i, f.origin.x, f.origin.y, f.size.width, f.size.height);
            failures++;
        }
    }
}
static NSCollectionLayoutItem *item(D *w, D *h) { return [NSCollectionLayoutItem itemWithLayoutSize:[NSCollectionLayoutSize sizeWithWidthDimension:w heightDimension:h]]; }
static NSCollectionLayoutSize *gs(D *w, D *h) { return [NSCollectionLayoutSize sizeWithWidthDimension:w heightDimension:h]; }
int main(void) { @autoreleasepool {
    NSCollectionLayoutGroup *g;
    g = [NSCollectionLayoutGroup horizontalGroupWithLayoutSize:gs([D absoluteDimension:400], [D absoluteDimension:40]) repeatingSubitem:item([D fractionalWidthDimension:0.3], [D fractionalHeightDimension:1]) count:3];
    g.interItemSpacing = [NSCollectionLayoutSpacing fixedSpacing:10];
    static const CGRect e0[] = {{{0,0},{114,40}}, {{124,0},{114,40}}, {{248,0},{114,40}}, {{0,40},{114,40}}, {{124,40},{114,40}}, {{248,40},{114,40}}};
    run("frac.3x3", g, 6, e0);
    g = [NSCollectionLayoutGroup horizontalGroupWithLayoutSize:gs([D absoluteDimension:400], [D absoluteDimension:40]) repeatingSubitem:item([D fractionalWidthDimension:0.5], [D fractionalHeightDimension:1]) count:5];
    static const CGRect e1[] = {{{0,0},{200,40}}, {{200,0},{200,40}}, {{400,0},{200,40}}, {{600,0},{200,40}}, {{800,0},{200,40}}, {{0,40},{200,40}}, {{200,40},{200,40}}};
    run("frac.5x5", g, 7, e1);
    g = [NSCollectionLayoutGroup horizontalGroupWithLayoutSize:gs([D absoluteDimension:400], [D absoluteDimension:40]) repeatingSubitem:item([D absoluteDimension:50], [D absoluteDimension:30]) count:3];
    static const CGRect e2[] = {{{0,0},{50,30}}, {{50,0},{50,30}}, {{100,0},{50,30}}, {{0,40},{50,30}}};
    run("abs50x3", g, 4, e2);
    g = [NSCollectionLayoutGroup verticalGroupWithLayoutSize:gs([D absoluteDimension:400], [D absoluteDimension:100]) repeatingSubitem:item([D fractionalWidthDimension:1], [D fractionalHeightDimension:1]) count:4];
    g.interItemSpacing = [NSCollectionLayoutSpacing fixedSpacing:4];
    static const CGRect e3[] = {{{0,0},{400,88}}, {{0,92},{400,88}}, {{0,184},{400,88}}, {{0,276},{400,88}}, {{0,100},{400,88}}};
    run("vert4", g, 5, e3);
    g = [NSCollectionLayoutGroup horizontalGroupWithLayoutSize:gs([D fractionalWidthDimension:1], [D estimatedDimension:30]) repeatingSubitem:item([D fractionalWidthDimension:1], [D uniformAcrossSiblingsWithEstimate:30]) count:3];
    static const CGRect e4[] = {{{0,0},{400,40}}, {{400,0},{400,40}}, {{800,0},{400,40}}, {{0,40},{400,50}}, {{400,40},{400,50}}, {{800,40},{400,50}}};
    run("uniform", g, 6, e4);
    D *u = [D uniformAcrossSiblingsWithEstimate:33];
    if (!(u.dimension == 33 && u.isEstimated && u.isUniformAcrossSiblings && !u.isAbsolute && !u.isFractionalWidth
          && [u isEqual:[D uniformAcrossSiblingsWithEstimate:33]] && ![u isEqual:[D estimatedDimension:33]])) {
        printf("FAIL uniform dimension\n"); failures++;
    }
    printf(failures ? "FAIL %d\n" : "PASS\n", failures);
    return failures != 0;
} }
