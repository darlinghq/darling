/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <PencilKit/PKToolPicker.h>

@interface PKTool (Subclasses)
- (instancetype)initTool;
@end

@implementation PKEraserTool

- (instancetype)initWithEraserType:(PKEraserType)eraserType
{
	if ((self = [super initTool]))
		_eraserType = eraserType;
	return self;
}

@end

@implementation PKLassoTool

- (instancetype)init
{
	return [super initTool];
}

@end

/*
 * The state of the tool picker. Darling draws no picker, so it obscures nothing, and only the application changes the tool.
 * stateAutosaveName is kept, but no state is saved under it.
 *
 * QUIRK: observers hear of a tool or the ruler only when it changes; setting the same one again is silent. Evidence:
 * black-box observation with the public API on macOS 26.7.3 (tier 2). Test: tests/src/pencilkit_toolpicker.m.
 */
@implementation PKToolPicker {
	NSHashTable<id<PKToolPickerObserver>> *_observers;
	NSHashTable<UIResponder *> *_responders;
	BOOL _reportedVisible;
}

- (instancetype)init
{
	if ((self = [super init])) {
		_observers = [NSHashTable weakObjectsHashTable];
		_responders = [NSHashTable weakObjectsHashTable];
		_selectedTool = [[PKInkingTool alloc] initWithInkType:PKInkTypePen color:[UIColor blackColor]];
		_showsDrawingPolicyControls = YES;
		_stateAutosaveName = @"PKPaletteNamedDefaults";
	}
	return self;
}

- (void)addObserver:(id<PKToolPickerObserver>)observer
{
	[_observers addObject:observer];
}

- (void)removeObserver:(id<PKToolPickerObserver>)observer
{
	[_observers removeObject:observer];
}

- (void)tellObservers:(SEL)selector with:(void (NS_NOESCAPE ^)(id<PKToolPickerObserver>))block
{
	for (id<PKToolPickerObserver> observer in _observers.allObjects)
		if ([_observers containsObject:observer] && [observer respondsToSelector:selector]) /* An earlier one may have removed it. */
			block(observer);
}

- (void)setSelectedTool:(PKTool *)tool
{
	if (tool == _selectedTool)
		return;
	_selectedTool = tool;
	[self tellObservers:@selector(toolPickerSelectedToolDidChange:) with:^(id<PKToolPickerObserver> observer) {
		[observer toolPickerSelectedToolDidChange:self];
	}];
}

- (void)setRulerActive:(BOOL)active
{
	if (active == _rulerActive)
		return;
	_rulerActive = active;
	[self tellObservers:@selector(toolPickerIsRulerActiveDidChange:) with:^(id<PKToolPickerObserver> observer) {
		[observer toolPickerIsRulerActiveDidChange:self];
	}];
}

- (BOOL)isVisible
{
	for (UIResponder *responder in _responders)
		if (responder.isFirstResponder)
			return YES;
	return NO;
}

/*
 * The picker is visible while one of these responders is the first responder, as Apple documents. A later change of the
 * first responder shows in isVisible, but observers are told only here, because UIResponder does not report it.
 */
- (void)setVisible:(BOOL)visible forFirstResponder:(UIResponder *)responder
{
	if (visible)
		[_responders addObject:responder];
	else
		[_responders removeObject:responder];
	if (self.isVisible == _reportedVisible)
		return;
	_reportedVisible = !_reportedVisible;
	[self tellObservers:@selector(toolPickerVisibilityDidChange:) with:^(id<PKToolPickerObserver> observer) {
		[observer toolPickerVisibilityDidChange:self];
	}];
}

- (CGRect)frameObscuredInView:(UIView *)view
{
	return CGRectNull;
}

@end
