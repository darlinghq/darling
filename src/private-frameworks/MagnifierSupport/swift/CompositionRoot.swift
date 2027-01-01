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
    @State private var session: AVCaptureSession?
    @State private var zoom = 1.0

    var body: some View {
        VStack {
            if let session {
                CameraPreview(session: session, zoom: zoom)
                Slider(value: $zoom, in: 1...8) { Text("Zoom") }
                    .padding()
            } else {
                Text("No camera is available.")
            }
        }
        .frame(minWidth: 480, maxWidth: .infinity, minHeight: 360, maxHeight: .infinity)
        .task {
            guard await AVCaptureDevice.requestAccess(forMediaType: .video) else { return }
            session = startedSession()
        }
        .onDisappear {
            session?.stopRunning()
            session = nil
        }
    }

    private func startedSession() -> AVCaptureSession? {
        guard let camera = AVCaptureDevice.defaultDevice(withMediaType: .video),
              let input = try? AVCaptureDeviceInput(device: camera) else { return nil }
        let session = AVCaptureSession()
        guard session.canAddInput(input) else { return nil }
        session.addInput(input)
        session.startRunning()
        return session
    }
}

private struct CameraPreview: NSViewRepresentable {
    let session: AVCaptureSession
    let zoom: Double

    func makeNSView(context: Context) -> NSView {
        let view = NSView()
        view.layer = AVCaptureVideoPreviewLayer(session: session)
        view.wantsLayer = true
        return view
    }

    func updateNSView(_ view: NSView, context: Context) {
        // Zoom is a crop of the middle of the picture.
        let side = 1 / zoom
        view.layer?.contentsRect = CGRect(x: (1 - side) / 2, y: (1 - side) / 2, width: side, height: side)
    }
}
