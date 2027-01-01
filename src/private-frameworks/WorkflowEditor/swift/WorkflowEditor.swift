// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import AppKit
import CoreGraphics
import Foundation
import WorkflowEditorShims

private let logNoRunningOnce: Void = {
    NSLog("WorkflowEditor: running workflows is not implemented")
}()

private let logNoPickingOnce: Void = {
    NSLog("WorkflowEditor: picking parameters for import questions is not implemented")
}()

public enum WorkflowActionRemovalMode: Equatable, Hashable, Sendable {
    case immediate
    case askUser
}

public protocol TableItem {}

private struct _ActionDragTableItem: TableItem {
    weak var action: AnyObject?
}

public struct MoveParameters: Equatable, Hashable, Sendable {
    public init() {}
}

public struct ActionPreviewView {
    public let action: WFAction
    public let width: CGFloat?

    public init(action: WFAction, width: CGFloat?) {
        self.action = action
        self.width = width.flatMap { ($0.isFinite && $0 >= 0) ? $0 : nil }
    }
}

open class EditorDragItem {
    public let moveParameters: MoveParameters?
    public weak var sourceView: NSView?
    public let item: any TableItem
    public let width: CGFloat
    public let pasteboardWriter: any NSPasteboardWriting

    public init(
        moveParameters: MoveParameters?,
        sourceView: NSView?,
        item: any TableItem,
        width: CGFloat,
        pasteboardWriter: any NSPasteboardWriting
    ) {
        self.moveParameters = moveParameters
        self.sourceView = sourceView
        self.item = item
        self.width = width.isFinite ? max(0, width) : 0
        self.pasteboardWriter = pasteboardWriter
    }
}

public protocol EditorDragGestureRecognizerItemProvider: AnyObject {
    func dragGestureRecognizer(
        _ recognizer: EditorDragGestureRecognizer,
        dragItemsAt point: CGPoint
    ) -> [EditorDragItem]
}

open class EditorDragGestureRecognizer: NSGestureRecognizer {
    open weak var itemProvider: (any EditorDragGestureRecognizerItemProvider)?
}

public protocol EditorHostingViewControllerDelegate: AnyObject {
    func actionsDidChangeInEditorHostingViewController(_ controller: EditorHostingViewController)
    func editorHostingViewController(
        _ controller: EditorHostingViewController,
        didChangeRunningState isRunning: Bool,
        fractionCompleted: Double,
        isWaiting: Bool
    )
    func editorHostingViewController(
        _ controller: EditorHostingViewController,
        actionSelectionDidChange action: WFAction?
    )
    func editorHostingViewController(
        _ controller: EditorHostingViewController,
        didChangeVariablePickingState isPicking: Bool
    )
    func editorHostingViewControllerDidFinishRunning(
        _ controller: EditorHostingViewController,
        cancelled: Bool
    )
}

open class EditorHostingViewController: NSViewController {
    public final let workflow: WFWorkflow
    open weak var delegate: (any EditorHostingViewControllerDelegate)?
    open weak var auxiliaryViewPresenter: (any WFEditorAuxiliaryViewPresenter)?
    open var triggerInputType: WFContentItem.Type?
    open var actionCanvasWidth: CGFloat = 360
    open var canShowEmptyState: Bool = true
    open var canShowInputAction: Bool = false
    open var showOutputVariables: Bool = false
    open var isRunning: Bool = false

    private var managedActions: [AnyObject] = []
    private var selectedAction: AnyObject?

    public init(workflow: WFWorkflow) {
        self.workflow = workflow
        super.init(nibName: nil, bundle: nil)
    }

    @available(*, unavailable)
    public required init?(coder: NSCoder) {
        fatalError("init(coder:) has not been implemented")
    }

    open override func loadView() {
        self.view = NSView(frame: .zero)
    }

    open func appendAction(_ action: WFAction, selectionAware: Bool) {
        managedActions.append(action)
        delegate?.actionsDidChangeInEditorHostingViewController(self)
        if selectionAware {
            selectedAction = action
            delegate?.editorHostingViewController(self, actionSelectionDidChange: action)
        }
    }

    open func removeActions(_ actions: [WFAction], mode: WorkflowActionRemovalMode) {
        _ = mode
        let toRemove = Set(actions.map(ObjectIdentifier.init))
        let beforeCount = managedActions.count
        managedActions.removeAll { toRemove.contains(ObjectIdentifier($0)) }
        let didRemove = managedActions.count != beforeCount
        var clearedSelection = false
        if let sel = selectedAction, toRemove.contains(ObjectIdentifier(sel)) {
            selectedAction = nil
            clearedSelection = true
        }
        if didRemove {
            delegate?.actionsDidChangeInEditorHostingViewController(self)
        }
        if clearedSelection {
            delegate?.editorHostingViewController(self, actionSelectionDidChange: nil)
        }
    }

    open func showActionError(_ message: String, for action: WFAction) {
        _ = (message, action)
    }

    open func scroll(to action: WFAction) {
        selectedAction = action
        delegate?.editorHostingViewController(self, actionSelectionDidChange: action)
    }

    open func performScrollingTest(named testName: String) {
        _ = testName
    }

    open func run(with source: WFWorkflowRunSource) {
        // Nothing executes a workflow, so a run is over at once, as a cancelled one, and is never reported as running.
        _ = source
        _ = logNoRunningOnce
        guard !isRunning else { return }
        delegate?.editorHostingViewControllerDidFinishRunning(self, cancelled: true)
    }

    open func stop() {
        guard isRunning else { return }
        isRunning = false
        delegate?.editorHostingViewController(self, didChangeRunningState: false, fractionCompleted: 1.0, isWaiting: false)
        delegate?.editorHostingViewControllerDidFinishRunning(self, cancelled: true)
    }

    open func startPickingParametersForImportQuestions(
        excluding parameters: [WFParameter],
        onSelect: @escaping (WFAction, WFParameter) -> Void
    ) {
        // There is no canvas to pick on and nothing would ever end the picking, so it is not reported as started.
        _ = (parameters, onSelect)
        _ = logNoPickingOnce
    }
}

extension WFAction {
    public func makeItemForDragPreview() -> any TableItem {
        _ActionDragTableItem(action: self)
    }
}
