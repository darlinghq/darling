/*
 * Copyright (C) 2026 Darling Developers
 *
 * This file is part of Darling.
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#ifndef WORKFLOWEDITOR_SHIMS_H
#define WORKFLOWEDITOR_SHIMS_H

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

@protocol WFEditorAuxiliaryViewPresenter <NSObject>
@end

@interface WFAction : NSObject
@end

@interface WFContentItem : NSObject
@end

@interface WFParameter : NSObject
@end

@interface WFWorkflow : NSObject
@end

typedef NSString * WFWorkflowRunSource NS_TYPED_EXTENSIBLE_ENUM;

NS_ASSUME_NONNULL_END

#endif /* WORKFLOWEDITOR_SHIMS_H */
