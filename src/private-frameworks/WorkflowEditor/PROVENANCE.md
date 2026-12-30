# Provenance: WorkflowEditor.framework

- **Install path**: `/System/Library/PrivateFrameworks/WorkflowEditor.framework/Versions/A/WorkflowEditor` (private Swift framework).
- **Clean-room sources**:
  - Exported Swift symbol list (43 symbols) from uncached dynamic linker demand analysis (rung 5).
  - Public `AppKit` (`NSViewController`, `NSGestureRecognizer`, `NSView`, `NSPasteboardWriting`), `Foundation`, and `CoreGraphics` (`CGFloat`, `CGPoint`) interfaces (rung 3).
- **Unobserved / inferred details (`GUESS`)**:
  - Internal `WorkflowEditorShims` Objective-C forward declarations (`WFAction`, `WFContentItem`, `WFParameter`, `WFWorkflow`, `WFEditorAuxiliaryViewPresenter`, and `WFWorkflowRunSource`) are clean-room shims matching the Swift Clang importer ABI (`GUESS`).
  - `NSViewController` (with programmatic `loadView()` installing an empty `NSView`) and `NSGestureRecognizer` superclasses, `MoveParameters` empty struct + conformances, `ActionPreviewView`/`EditorDragItem` stored properties and non-finite/negative width clamping, default property values (`actionCanvasWidth == 360`, `canShowEmptyState == true`, `canShowInputAction == false`, `showOutputVariables == false`), `WorkflowActionRemovalMode.immediate`, `TableItem` protocol shape, and in-memory action state transitions in `EditorHostingViewController` are clean-room implementations (`GUESS`).
- **Not implemented**: workflows are not executed, so `run(with:)` reports only that the run finished, cancelled, and `startPickingParametersForImportQuestions` reports nothing (a choice of this implementation, not observed behaviour).
