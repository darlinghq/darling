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


#import <UIKit/UISymbolEffectCompletion.h>

@implementation UISymbolEffectCompletionContext
- (BOOL)isFinished { return NO; }
- (id)sender { return nil; }
- (id)effect { return nil; }
- (id)contentTransition { return nil; }
@end

@implementation UISymbolContentTransition {
	id _contentTransition, _options;
}

+ (instancetype)transitionWithContentTransition:(id)contentTransition
{
	return [self transitionWithContentTransition:contentTransition options:nil];
}

+ (instancetype)transitionWithContentTransition:(id)contentTransition options:(id)options
{
	UISymbolContentTransition *transition = [[self alloc] init];
	transition->_contentTransition = contentTransition;
	transition->_options = options;
	return transition;
}

- (id)contentTransition { return _contentTransition; }
- (id)options { return _options; }

@end
