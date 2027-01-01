/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#ifndef UIKIT_UITEXTEXTRAS_H
#define UIKIT_UITEXTEXTRAS_H

#import <UIKit/UITextInputSupport.h>
#import <UIKit/UIControl.h>
#import <UIKit/UIViewController.h>
#import <UIKit/UIInteraction.h>
#import <UIKit/UIDragDropSession.h>
#import <UIKit/UIDropInteraction.h>
#import <UIKit/UIDragInteraction.h>
#import <UIKit/UITargetedPreview.h>
#import <UIKit/UIDragItem.h>
#import <UIKit/UIColor.h>
#import <UIKit/UIWindowScene.h>
#import <UIKit/UIPasteControl.h>
#import <UIKit/UIIndirectScribbleInteraction.h>
#import <UIKit/UIInputView.h>
#import <AppKit/NSLayoutManager.h>
#import <UIKit/UITextField.h>

NS_ASSUME_NONNULL_BEGIN

#pragma mark - Writing Tools (not available in Darling)

typedef NS_ENUM(NSInteger, UIWritingToolsCoordinatorState) {
	UIWritingToolsCoordinatorStateInactive,
	UIWritingToolsCoordinatorStateNoninteractive,
	UIWritingToolsCoordinatorStateInteractiveResting,
	UIWritingToolsCoordinatorStateInteractiveStreaming,
};

typedef NS_ENUM(NSInteger, UIWritingToolsCoordinatorTextUpdateReason) {
	UIWritingToolsCoordinatorTextUpdateReasonTyping,
	UIWritingToolsCoordinatorTextUpdateReasonUndoRedo,
};

typedef NS_ENUM(NSInteger, UIWritingToolsCoordinatorTextReplacementReason) {
	UIWritingToolsCoordinatorTextReplacementReasonInteractive,
	UIWritingToolsCoordinatorTextReplacementReasonNoninteractive,
};

typedef NS_ENUM(NSInteger, UIWritingToolsCoordinatorContextScope) {
	UIWritingToolsCoordinatorContextScopeUserSelection,
	UIWritingToolsCoordinatorContextScopeFullDocument,
	UIWritingToolsCoordinatorContextScopeVisibleArea,
};

typedef NS_ENUM(NSInteger, UIWritingToolsCoordinatorTextAnimation) {
	UIWritingToolsCoordinatorTextAnimationAnticipate,
	UIWritingToolsCoordinatorTextAnimationRemove,
	UIWritingToolsCoordinatorTextAnimationInsert,
};

FOUNDATION_EXPORT NSString *UIWritingToolsCoordinatorTextAnimationDebugDescription(
    UIWritingToolsCoordinatorTextAnimation textAnimation);

@protocol UIWritingToolsCoordinatorDelegate <NSObject>
@end

@interface UIWritingToolsCoordinator : NSObject <UIInteraction>
@property (class, nonatomic, readonly) BOOL isWritingToolsAvailable;
- (instancetype)initWithDelegate:(nullable id<UIWritingToolsCoordinatorDelegate>)delegate;
@property (nullable, nonatomic, weak, readonly) id<UIWritingToolsCoordinatorDelegate> delegate;
@property (nullable, nonatomic, weak) UIView *effectContainerView;
@property (nullable, nonatomic, weak) UIView *decorationContainerView;
@property (nonatomic, readonly) UIWritingToolsCoordinatorState state;
@property (nonatomic) UIWritingToolsBehavior preferredBehavior;
@property (nonatomic, readonly) UIWritingToolsBehavior behavior;
@property (nonatomic) UIWritingToolsResultOptions preferredResultOptions;
@property (nonatomic, readonly) UIWritingToolsResultOptions resultOptions;
@property (nonatomic) BOOL includesTextListMarkers;
- (void)stopWritingTools;
- (void)updateRange:(NSRange)range withText:(NSAttributedString *)replacementText
	reason:(UIWritingToolsCoordinatorTextUpdateReason)reason forContextWithIdentifier:(NSUUID *)contextID;
- (void)updateForReflowedTextInContextWithIdentifier:(NSUUID *)contextID;
@end

@interface UIWritingToolsCoordinatorContext : NSObject
- (instancetype)initWithAttributedString:(NSAttributedString *)attributedString range:(NSRange)range;
@property (nonatomic, readonly, copy) NSAttributedString *attributedString;
@property (nonatomic, readonly) NSRange range;
@property (nonatomic, readonly) NSUUID *identifier;
@property (nonatomic, readonly) NSRange resolvedRange;
@end

@interface UIWritingToolsCoordinatorAnimationParameters : NSObject
@property (nonatomic, readonly) CGFloat duration;
@property (nonatomic, readonly) CGFloat delay;
@property (nullable, nonatomic, copy) void (^progressHandler)(float progress);
@property (nullable, nonatomic, copy) void (^completionHandler)(void);
@end

#pragma mark - Text formatting

typedef NSDictionary<NSAttributedStringKey, id> *_Nonnull (^UITextAttributesConversionHandler)(
	NSDictionary<NSAttributedStringKey, id> *);

@protocol UITextFormattingCoordinatorDelegate <NSObject>
- (void)updateTextAttributesWithConversionHandler:(NS_NOESCAPE UITextAttributesConversionHandler)conversionHandler;
@end

@interface UITextFormattingCoordinator : NSObject
@property (nullable, nonatomic, weak) id<UITextFormattingCoordinatorDelegate> delegate;
@property (class, nonatomic, readonly, getter=isFontPanelVisible) BOOL fontPanelVisible;
+ (instancetype)textFormattingCoordinatorForWindowScene:(UIWindowScene *)windowScene;
- (instancetype)initWithWindowScene:(UIWindowScene *)windowScene;
- (void)setSelectedAttributes:(NSDictionary<NSAttributedStringKey, id> *)attributes isMultiple:(BOOL)flag;
+ (void)toggleFontPanel:(id)sender;
@end

#pragma mark - Spelling

@interface UITextChecker : NSObject
- (NSRange)rangeOfMisspelledWordInString:(NSString *)stringToCheck range:(NSRange)range
	startingAt:(NSInteger)startingOffset wrap:(BOOL)wrapFlag language:(NSString *)language;
- (nullable NSArray<NSString *> *)guessesForWordRange:(NSRange)range inString:(NSString *)string
	language:(NSString *)language;
- (nullable NSArray<NSString *> *)completionsForPartialWordRange:(NSRange)range inString:(NSString *)string
	language:(NSString *)language;
- (void)ignoreWord:(NSString *)wordToIgnore;
@property (nullable, nonatomic, strong) NSArray<NSString *> *ignoredWords;
+ (void)learnWord:(NSString *)word;
+ (BOOL)hasLearnedWord:(NSString *)word;
+ (void)unlearnWord:(NSString *)word;
@property (class, nonatomic, readonly) NSArray<NSString *> *availableLanguages;
@end

#pragma mark - Pencil

typedef NS_ENUM(NSInteger, UIPencilPreferredAction) {
	UIPencilPreferredActionIgnore,
	UIPencilPreferredActionSwitchEraser,
	UIPencilPreferredActionSwitchPrevious,
	UIPencilPreferredActionShowColorPalette,
	UIPencilPreferredActionShowInkAttributes,
	UIPencilPreferredActionShowContextualPalette,
	UIPencilPreferredActionRunSystemShortcut,
};

typedef NS_ENUM(NSUInteger, UIPencilInteractionPhase) {
	UIPencilInteractionPhaseBegan,
	UIPencilInteractionPhaseChanged,
	UIPencilInteractionPhaseEnded,
	UIPencilInteractionPhaseCancelled,
};

@interface UIPencilHoverPose : NSObject
@property (nonatomic, readonly) CGPoint location;
@property (nonatomic, readonly) CGFloat zOffset;
@property (nonatomic, readonly) CGFloat azimuthAngle;
@property (nonatomic, readonly) CGVector azimuthUnitVector;
@property (nonatomic, readonly) CGFloat altitudeAngle;
@property (nonatomic, readonly) CGFloat rollAngle;
@end

@interface UIPencilInteractionTap : NSObject
@property (nonatomic, readonly) NSTimeInterval timestamp;
@property (nullable, nonatomic, readonly, strong) UIPencilHoverPose *hoverPose;
@end

@interface UIPencilInteractionSqueeze : NSObject
@property (nonatomic, readonly) NSTimeInterval timestamp;
@property (nonatomic, readonly) UIPencilInteractionPhase phase;
@property (nullable, nonatomic, readonly, strong) UIPencilHoverPose *hoverPose;
@end

@protocol UIPencilInteractionDelegate <NSObject>
@end

@interface UIPencilInteraction : NSObject <UIInteraction>
@property (class, nonatomic, readonly) UIPencilPreferredAction preferredTapAction;
@property (class, nonatomic, readonly) UIPencilPreferredAction preferredSqueezeAction;
@property (class, nonatomic, readonly) BOOL prefersPencilOnlyDrawing;
@property (class, nonatomic, readonly) BOOL prefersHoverToolPreview;
- (instancetype)initWithDelegate:(id<UIPencilInteractionDelegate>)delegate;
@property (nullable, nonatomic, weak) id<UIPencilInteractionDelegate> delegate;
@property (nonatomic, getter=isEnabled) BOOL enabled;
@end

#pragma mark - Text drag, drop and paste

typedef NS_OPTIONS(NSInteger, UITextDragOptions) {
	UITextDragOptionsNone = 0,
	UITextDragOptionStripTextColorFromPreviews = 1 << 0,
};

typedef NS_ENUM(NSUInteger, UITextDropAction) {
	UITextDropActionInsert,
	UITextDropActionReplaceSelection,
	UITextDropActionReplaceAll,
};

typedef NS_ENUM(NSUInteger, UITextDropProgressMode) {
	UITextDropProgressModeSystem,
	UITextDropProgressModeCustom,
};

typedef NS_ENUM(NSUInteger, UITextDropPerformer) {
	UITextDropPerformerView,
	UITextDropPerformerDelegate,
};

typedef NS_ENUM(NSUInteger, UITextDropEditability) {
	UITextDropEditabilityNo,
	UITextDropEditabilityTemporary,
	UITextDropEditabilityYes,
};

@protocol UITextDragDelegate <NSObject>
@end
@protocol UITextDropDelegate <NSObject>
@end
@protocol UITextPasteDelegate <NSObject>
@end
@protocol UITextDragRequest <NSObject>
@end
@protocol UITextDropRequest <NSObject>
@end
@protocol UITextPasteItem <NSObject>
@end
@protocol UITextDraggable <UITextInput>
@property (nullable, nonatomic, weak) id<UITextDragDelegate> textDragDelegate;
@property (nullable, nonatomic, readonly) UIDragInteraction *textDragInteraction;
@property (nonatomic, readonly, getter=isTextDragActive) BOOL textDragActive;
@property (nonatomic) UITextDragOptions textDragOptions;
@end
@protocol UITextDroppable <UITextInput>
@property (nullable, nonatomic, weak) id<UITextDropDelegate> textDropDelegate;
@property (nullable, nonatomic, readonly) UIDropInteraction *textDropInteraction;
@property (nonatomic, readonly, getter=isTextDropActive) BOOL textDropActive;
@end
@protocol UITextPasteConfigurationSupporting <NSObject>
@property (nullable, nonatomic, weak) id<UITextPasteDelegate> pasteDelegate;
@end

/* UITextView.h imports this header, so its conformance is declared there. */
@interface UITextField (UITextDragAndDrop) <UITextDraggable, UITextDroppable, UITextPasteConfigurationSupporting>
@end

@interface UITextDropProposal : UIDropProposal <NSCopying>
@property (nonatomic) UITextDropAction dropAction;
@property (nonatomic) UITextDropProgressMode dropProgressMode;
@property (nonatomic) BOOL useFastSameViewOperations;
@property (nonatomic) UITextDropPerformer dropPerformer;
@end

@interface UITextDragPreviewRenderer : NSObject
- (instancetype)initWithLayoutManager:(NSLayoutManager *)layoutManager range:(NSRange)range;
- (instancetype)initWithLayoutManager:(NSLayoutManager *)layoutManager range:(NSRange)range unifyRects:(BOOL)unifyRects;
@property (nonatomic, readonly) NSLayoutManager *layoutManager;
@property (nonatomic, readonly) UIImage *image;
@property (nonatomic, readonly) CGRect firstLineRect;
@property (nonatomic, readonly) CGRect bodyRect;
@property (nonatomic, readonly) CGRect lastLineRect;
- (void)adjustFirstLineRect:(inout CGRect *)firstLineRect bodyRect:(inout CGRect *)bodyRect
	lastLineRect:(inout CGRect *)lastLineRect textOrigin:(CGPoint)origin;
@end

NS_ASSUME_NONNULL_END

#endif
