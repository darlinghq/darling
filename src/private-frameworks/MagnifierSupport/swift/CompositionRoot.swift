// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2027 Darling Developers

import AppKit
import AVFoundation
import SwiftUI

public enum CompositionRoot {
    // GUESS: the title, the layout and the range of the zoom are our own.
    @MainActor public static var mainScene: some Scene {
        Window("Magnifier", id: "main") {
            MagnifierView()
        }
    }
}

private struct MagnifierView: View {
    @State private var camera: Camera?
    @State private var message = "Waiting for access to the camera."
    @State private var zoom = 1.0

    var body: some View {
        VStack {
            // The message stays behind the picture: a camera that fails to start leaves only an empty layer.
            ZStack {
                Text(message)
                if let camera {
                    CameraPreview(layer: camera.preview, zoom: zoom)
                }
            }
            .frame(maxWidth: .infinity, maxHeight: .infinity)
            if camera != nil {
                Slider(value: $zoom, in: 1...8) { Text("Zoom") }
                    .padding()
            }
        }
        .frame(minWidth: 480, maxWidth: .infinity, minHeight: 360, maxHeight: .infinity)
        .task { await showCamera() }
        .onDisappear { camera?.stop() }
    }

    @MainActor private func showCamera() async {
        if camera == nil {
            let device = await defaultCamera()
            guard !Task.isCancelled else { return }
            guard let device else {
                message = "No camera is available."
                return
            }
            let granted = await AVCaptureDevice.requestAccess(forMediaType: .video)
            guard !Task.isCancelled else { return }
            guard granted else {
                message = "Access to the camera was not granted."
                return
            }
            camera = Camera(device: device)
            message = camera == nil ? "The camera cannot be used." : "Waiting for the camera picture."
        }
        guard let camera else { return }
        let running = await camera.start()
        // A cancelled task means that the view has gone and stopped the camera.
        if !running, !Task.isCancelled {
            message = "The camera could not be started."
        }
    }
}

/// The first look for a camera can wait seconds for PipeWire, so it is made off the main thread.
private func defaultCamera() async -> sending AVCaptureDevice? {
    AVCaptureDevice.defaultDevice(withMediaType: .video)
}

/// A session with its preview. It is connected on the main thread; starting it can block for seconds, so it starts and
/// stops on a queue of its own.
private struct Camera {
    let preview: AVCaptureVideoPreviewLayer
    private let session = AVCaptureSession()
    private let queue = DispatchQueue(label: "org.darlinghq.MagnifierSupport.camera")

    init?(device: AVCaptureDevice) {
        guard let input = try? AVCaptureDeviceInput(device: device), session.canAddInput(input) else { return nil }
        session.addInput(input)
        // Connected before the start, as a start without an output starts no camera.
        preview = AVCaptureVideoPreviewLayer(session: session)
    }

    /// Whether the session says that it runs once the start has returned.
    @MainActor func start() async -> Bool {
        nonisolated(unsafe) let session = session
        return await withCheckedContinuation { done in
            queue.async {
                session.startRunning()
                done.resume(returning: session.isRunning)
            }
        }
    }

    func stop() {
        nonisolated(unsafe) let session = session
        queue.async { session.stopRunning() }
    }
}

private struct CameraPreview: NSViewRepresentable {
    let layer: AVCaptureVideoPreviewLayer
    let zoom: Double

    func makeNSView(context: Context) -> NSView {
        let view = NSView()
        view.layer = layer
        view.wantsLayer = true
        return view
    }

    func updateNSView(_ view: NSView, context: Context) {
        // Zoom is a crop of the middle of the picture.
        let side = 1 / zoom
        layer.contentsRect = CGRect(x: (1 - side) / 2, y: (1 - side) / 2, width: side, height: side)
    }
}
