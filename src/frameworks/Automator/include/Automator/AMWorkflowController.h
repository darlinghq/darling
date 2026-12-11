/*
 This file is part of Darling.

 Copyright (C) 2019 Lubos Dolezel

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

#include <AppKit/AppKit.h>

@class AMWorkflow, AMWorkflowView;

@interface AMWorkflowController : NSController
{
    AMWorkflow *_workflow;
    AMWorkflowView *_workflowView;
    id _delegate;
    BOOL _runLocally;
}

@property (strong) AMWorkflow *workflow;
@property (strong) AMWorkflowView *workflowView;
@property (assign) id delegate;
@property (readonly) BOOL canRun;
@property (readonly, getter=isRunning) BOOL running;
@property (readonly, getter=isPaused) BOOL paused;

// Not part of the public header.
- (void)setRunLocally:(BOOL)runLocally;

@end
