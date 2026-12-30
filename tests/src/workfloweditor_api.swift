// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import AppKit
import CoreGraphics
import Darwin
import Foundation
import WorkflowEditor
import WorkflowEditorShims

private var passed = 0
private var failed = 0

private func check(_ cond: @autoclosure () -> Bool, _ name: String) {
    if cond() {
        passed += 1
    } else {
        print("FAIL: \(name)")
        failed += 1
    }
}

private final class MockAuxiliaryPresenter: NSObject, WFEditorAuxiliaryViewPresenter {}

private final class MockPasteboardWriter: NSObject, NSPasteboardWriting {
    func writableTypes(for pasteboard: NSPasteboard) -> [NSPasteboard.PasteboardType] {
        [.string]
    }
    func pasteboardPropertyList(forType type: NSPasteboard.PasteboardType) -> Any? {
        "action"
    }
}

private final class MockDragProvider: EditorDragGestureRecognizerItemProvider {
    var queriedPoint: CGPoint?
    func dragGestureRecognizer(
        _ recognizer: EditorDragGestureRecognizer,
        dragItemsAt point: CGPoint
    ) -> [EditorDragItem] {
        queriedPoint = point
        let action = WFAction()
        return [EditorDragItem(
            moveParameters: MoveParameters(),
            sourceView: nil,
            item: action.makeItemForDragPreview(),
            width: 240,
            pasteboardWriter: MockPasteboardWriter()
        )]
    }
}

private final class MockEditorDelegate: EditorHostingViewControllerDelegate {
    var actionsChangedCount = 0
    var runningStates: [(Bool, Double, Bool)] = []
    var selectedAction: WFAction?
    var selectionEvents = 0
    var variablePickingState: Bool?
    var finishedCancelled: Bool?
    weak var lastController: EditorHostingViewController?
    var onSelectionChange: ((EditorHostingViewController, WFAction?) -> Void)?

    func actionsDidChangeInEditorHostingViewController(_ controller: EditorHostingViewController) {
        lastController = controller
        actionsChangedCount += 1
    }
    func editorHostingViewController(
        _ controller: EditorHostingViewController,
        didChangeRunningState isRunning: Bool,
        fractionCompleted: Double,
        isWaiting: Bool
    ) {
        lastController = controller
        runningStates.append((isRunning, fractionCompleted, isWaiting))
    }
    func editorHostingViewController(
        _ controller: EditorHostingViewController,
        actionSelectionDidChange action: WFAction?
    ) {
        lastController = controller
        selectedAction = action
        selectionEvents += 1
        onSelectionChange?(controller, action)
    }
    func editorHostingViewController(
        _ controller: EditorHostingViewController,
        didChangeVariablePickingState isPicking: Bool
    ) {
        lastController = controller
        variablePickingState = isPicking
    }
    func editorHostingViewControllerDidFinishRunning(
        _ controller: EditorHostingViewController,
        cancelled: Bool
    ) {
        lastController = controller
        finishedCancelled = cancelled
    }
}

private final class SubEditorHostingViewController: EditorHostingViewController {
    override init(workflow: WFWorkflow) {
        super.init(workflow: workflow)
    }
}

@main
struct WorkflowEditorAPITest {
    static func main() {
        // 1. Enums, MoveParameters, ActionPreviewView, DragItem, WFAction extension, weak refs
        check(WorkflowActionRemovalMode.askUser != .immediate, "WorkflowActionRemovalMode cases")
        let wf = WFWorkflow()
        let act1 = WFAction()
        let act2 = WFAction()
        let act3 = WFAction()
        let param = WFParameter()

        let preview = ActionPreviewView(action: act1, width: 320)
        let zeroPreview = ActionPreviewView(action: act1, width: 0)
        let nilPreview = ActionPreviewView(action: act1, width: nil)
        let badPreview = ActionPreviewView(action: act1, width: -10)
        let nanPreview = ActionPreviewView(action: act1, width: .nan)
        let infPreview = ActionPreviewView(action: act1, width: .infinity)
        let negInfPreview = ActionPreviewView(action: act1, width: -.infinity)
        check(preview.action === act1 && preview.width == 320 && zeroPreview.width == 0 && nilPreview.width == nil && badPreview.width == nil && nanPreview.width == nil && infPreview.width == nil && negInfPreview.width == nil, "ActionPreviewView width guards")

        let writer = MockPasteboardWriter()
        let previewItem = act1.makeItemForDragPreview()
        let dragNeg = EditorDragItem(moveParameters: MoveParameters(), sourceView: nil, item: previewItem, width: -20, pasteboardWriter: writer)
        let dragNaN = EditorDragItem(moveParameters: nil, sourceView: nil, item: previewItem, width: .nan, pasteboardWriter: writer)
        let dragInf = EditorDragItem(moveParameters: nil, sourceView: nil, item: previewItem, width: .infinity, pasteboardWriter: writer)
        let dragNegInf = EditorDragItem(moveParameters: nil, sourceView: nil, item: previewItem, width: -.infinity, pasteboardWriter: writer)
        let dragZero = EditorDragItem(moveParameters: nil, sourceView: nil, item: previewItem, width: 0, pasteboardWriter: writer)
        check(dragNeg.width == 0 && dragNeg.moveParameters != nil && dragNaN.width == 0 && dragNaN.moveParameters == nil && dragInf.width == 0 && dragNegInf.width == 0 && dragZero.width == 0, "EditorDragItem width clamping")

        var weakDragViewItem: EditorDragItem?
        autoreleasepool {
            let tmpView = NSView(frame: .zero)
            let item = EditorDragItem(moveParameters: nil, sourceView: tmpView, item: previewItem, width: 100, pasteboardWriter: writer)
            check(item.sourceView === tmpView, "EditorDragItem stores sourceView")
            weakDragViewItem = item
        }
        check(weakDragViewItem?.sourceView == nil, "EditorDragItem.sourceView is weak")

        let recognizer = EditorDragGestureRecognizer()
        autoreleasepool {
            let provider = MockDragProvider()
            recognizer.itemProvider = provider
            check(recognizer.itemProvider === provider, "EditorDragGestureRecognizer stores itemProvider")
            let dragItems = provider.dragGestureRecognizer(recognizer, dragItemsAt: CGPoint(x: 10, y: 20))
            check(dragItems.count == 1 && dragItems[0].width == 240 && provider.queriedPoint == CGPoint(x: 10, y: 20), "EditorDragGestureRecognizerItemProvider")
        }
        check(recognizer.itemProvider == nil, "EditorDragGestureRecognizer.itemProvider is weak")

        // 2. EditorHostingViewController loadView, subclassing, weak refs, lifecycle, re-entrancy
        let vc = SubEditorHostingViewController(workflow: wf)
        check(!vc.isViewLoaded, "view not loaded initially")
        _ = vc.view
        check(vc.isViewLoaded, "loadView creates programmatic NSView without nib crash")

        autoreleasepool {
            let tempDel = MockEditorDelegate()
            let tempAux = MockAuxiliaryPresenter()
            vc.delegate = tempDel
            vc.auxiliaryViewPresenter = tempAux
            check(vc.delegate === tempDel && vc.auxiliaryViewPresenter === tempAux, "delegate and auxiliaryViewPresenter assigned")
        }
        check(vc.delegate == nil && vc.auxiliaryViewPresenter == nil, "delegate and auxiliaryViewPresenter are weak")

        let del = MockEditorDelegate()
        let aux = MockAuxiliaryPresenter()
        vc.delegate = del
        vc.auxiliaryViewPresenter = aux
        vc.triggerInputType = WFContentItem.self
        vc.canShowEmptyState = false
        vc.canShowInputAction = true
        vc.showOutputVariables = true
        check(vc.workflow === wf && vc.triggerInputType === WFContentItem.self && vc.actionCanvasWidth > 0 && !vc.canShowEmptyState && vc.canShowInputAction && vc.showOutputVariables && !vc.isRunning, "EditorHostingViewController properties")

        vc.appendAction(act1, selectionAware: true)
        check(del.actionsChangedCount == 1 && del.selectedAction === act1 && del.selectionEvents == 1 && del.lastController === vc, "appendAction selectionAware")
        vc.appendAction(act2, selectionAware: false)
        check(del.actionsChangedCount == 2 && del.selectedAction === act1, "appendAction non-selectionAware")
        vc.showActionError("Boom", for: act1)

        // Removing non-selected action keeps selection intact
        vc.removeActions([act2], mode: .immediate)
        check(del.actionsChangedCount == 3 && del.selectedAction === act1 && del.selectionEvents == 1, "removeActions non-selected keeps selection")
        vc.removeActions([], mode: .immediate)
        check(del.actionsChangedCount == 3, "removeActions empty array is no-op")

        vc.appendAction(act2, selectionAware: false)
        vc.scroll(to: act2)
        check(del.selectedAction === act2 && del.selectionEvents == 2, "scroll(to:) updates selection")
        vc.performScrollingTest(named: "scrollTest")

        // Re-entrancy probe: appending inside actionSelectionDidChange during removeActions
        var reentrantAppended = false
        del.onSelectionChange = { ctrl, newSel in
            if newSel == nil && !reentrantAppended {
                reentrantAppended = true
                ctrl.appendAction(act3, selectionAware: false)
            }
        }
        vc.removeActions([act2], mode: .askUser)
        del.onSelectionChange = nil
        // actionsChangedCount: 4 (append act2) + 1 (remove act2) + 1 (reentrant append act3) = 6
        check(reentrantAppended && del.actionsChangedCount == 6 && del.selectedAction == nil && del.selectionEvents == 3, "removeActions re-entrancy preserves both notifications")
        vc.removeActions([act2], mode: .askUser)
        check(del.actionsChangedCount == 6, "removeActions no-op when absent")

        vc.run(with: WFWorkflowRunSource(rawValue: "editor"))
        check(vc.isRunning && del.runningStates.count == 1 && del.runningStates[0] == (true, 0.0, false), "run(with:) starts running")
        vc.run(with: WFWorkflowRunSource(rawValue: "editor"))
        check(del.runningStates.count == 1, "run(with:) idempotent while running")
        vc.stop()
        check(!vc.isRunning && del.runningStates.count == 2 && del.runningStates[1] == (false, 1.0, false) && del.finishedCancelled == true, "stop() stops and finishes")
        vc.stop()
        check(del.runningStates.count == 2, "stop() idempotent when stopped")

        // Regression probe: startPickingParametersForImportQuestions must not retain controller via closure
        weak var weakPickerVC: EditorHostingViewController?
        autoreleasepool {
            let pickerVC = EditorHostingViewController(workflow: wf)
            weakPickerVC = pickerVC
            pickerVC.delegate = del
            pickerVC.startPickingParametersForImportQuestions(excluding: [param]) { _, _ in
                _ = pickerVC.workflow
            }
            check(del.variablePickingState == true, "startPickingParametersForImportQuestions notifies delegate")
        }
        check(weakPickerVC == nil, "startPickingParametersForImportQuestions does not retain controller")

        // 3. Direct dladdr + dlsym image-ownership verification on WorkflowEditor
        let keySymbols = [
            "$s14WorkflowEditor0A17ActionRemovalModeO7askUseryA2CmFWC",
            "$s14WorkflowEditor0B21DragGestureRecognizerC12itemProviderAA0bcde4ItemG0_pSgvsTj",
            "$s14WorkflowEditor0B21HostingViewControllerC8workflowACSo10WFWorkflowC_tcfc",
            "$s14WorkflowEditor0B21HostingViewControllerC8workflowSo10WFWorkflowCvg",
            "$s14WorkflowEditor0B21HostingViewControllerC3run4withySo19WFWorkflowRunSourcea_tFTj",
            "$s14WorkflowEditor0B29HostingViewControllerDelegateMp",
            "$s14WorkflowEditor0B33DragGestureRecognizerItemProviderMp",
            "$s14WorkflowEditor0B8DragItemC14moveParameters10sourceView4item5width16pasteboardWriterAcA04MoveF0VSg_So6NSViewCSgAA05TableD0_p12CoreGraphics7CGFloatVSo19NSPasteboardWriting_ptcfC",
            "$s14WorkflowEditor14MoveParametersVMa",
            "$s14WorkflowEditor17ActionPreviewViewV6action5widthACSo8WFActionC_12CoreGraphics7CGFloatVSgtcfC",
            "$sSo8WFActionC14WorkflowEditorE22makeItemForDragPreviewAC05TableE0_pyF",
        ]
        var info = Dl_info()
        let firstAddr = dlsym(UnsafeMutableRawPointer(bitPattern: -2), keySymbols[0])
        var handle: UnsafeMutableRawPointer? = nil
        if let addr = firstAddr, dladdr(addr, &info) != 0, let fname = info.dli_fname {
            let path = String(cString: fname)
            let ok = path.hasSuffix("/WorkflowEditor.framework/Versions/A/WorkflowEditor") || path.hasSuffix("/WorkflowEditor.framework/WorkflowEditor")
            check(ok, "resolved image is WorkflowEditor (\(path))")
            if ok { handle = dlopen(fname, RTLD_NOLOAD | RTLD_LAZY) }
        }
        check(handle != nil, "WorkflowEditor framework image loaded")
        if let h = handle {
            defer { dlclose(h) }
            for sym in keySymbols {
                let symAddr = dlsym(h, sym)
                var symInfo = Dl_info()
                check(symAddr != nil && dladdr(symAddr, &symInfo) != 0 && symInfo.dli_fbase == info.dli_fbase, "symbol in WorkflowEditor: \(sym)")
            }
            check(dlsym(h, "__darling_workfloweditor_placeholder") == nil, "placeholder symbol hidden at runtime")
        }

        if failed == 0 {
            print("PASS: workfloweditor_api (\(passed)/\(passed) checks)")
        } else {
            print("FAIL: workfloweditor_api (\(passed) passed, \(failed) failed)")
            exit(1)
        }
    }
}
