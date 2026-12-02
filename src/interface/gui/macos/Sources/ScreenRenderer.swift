import AppKit
import SwiftUI

// `OpenBlood --render <screens.json> <directory>` draws every screen of a sample file
// (resources/screens) into <directory>/<id>.png, at the display scale. The sample service
// replies stand in for the service, so no mouse is needed. Each screen is drawn from the
// view hierarchy of a key window, without the title bar, and dialogs over a dimmed window.
// Controls take the accent color only in the active app, and macOS activates an app that
// Launch Services opens, so start it with `open -W -a OpenBlood.app --args --render ...`.
@MainActor
enum ScreenRenderer {
    private static let wideSize = CGSize(width: OnePageLayout.wideLayoutMinimumWidth, height: 600)
    private static let narrowSize = CGSize(width: 760, height: 830)

    static func run(_ arguments: [String]) -> Never {
        guard arguments.count == 2 else {
            FileHandle.standardError.write(Data("Usage: OpenBlood --render <screens.json> <directory>\n".utf8))
            exit(2)
        }
        let app = NSApplication.shared
        app.setActivationPolicy(.regular)
        app.appearance = NSAppearance(named: .darkAqua)
        Task {
            do {
                try await render(file: URL(filePath: arguments[0]), to: URL(filePath: arguments[1], directoryHint: .isDirectory))
                exit(0)
            } catch {
                FileHandle.standardError.write(Data("Render failed: \(error.localizedDescription)\n".utf8))
                exit(1)
            }
        }
        app.run()
        exit(0)
    }

    private static func render(file: URL, to directory: URL) async throws {
        let sample = try JSONSerialization.jsonObject(with: Data(contentsOf: file)) as? [String: Any]
        guard let base = sample?["replies"] as? [String: Any], let screens = sample?["screens"] as? [[String: Any]] else {
            throw CoreClientError.invalidReply
        }
        try FileManager.default.createDirectory(at: directory, withIntermediateDirectories: true)
        KeyboardLayout.usesKeyTitles = true
        NSApp.activate()
        for _ in 0..<50 where !NSApp.isActive {
            try await Task.sleep(for: .milliseconds(100))
        }
        guard NSApp.isActive else { throw RenderError.inactive }
        for screen in screens {
            guard let id = screen["id"] as? String else { continue }
            let replies = base.merging(screen["replies"] as? [String: Any] ?? [:]) { $1 }
            let dialog = screen["dialog"] as? [String: Any]
            let controller = DeviceController(client: CoreClient(sampleReplies: replies))
            await controller.refresh()

            let view: AnyView
            var size: CGSize
            if dialog?["kind"] as? String == "about" {
                view = AnyView(AboutView().preferredColorScheme(.dark))
                size = AboutView.size
            } else {
                view = AnyView(ScreenSnapshot(controller: controller, dialog: dialog))
                size = screen["layout"] as? String == "narrow" ? narrowSize : wideSize
                if let height = screen["height"] as? Double { size.height = height }
            }
            let image = try await draw(view, size: size)
            try image.write(to: directory.appending(path: "\(id).png"))
            print("rendered \(id)")
        }
    }

    private static func draw(_ view: AnyView, size: CGSize) async throws -> Data {
        let hosting = NSHostingView(rootView: view.frame(width: size.width, height: size.height))
        hosting.frame = CGRect(origin: .zero, size: size)
        // Off the visible screens, but ordered in and key, so controls draw as in an active window.
        let window = KeyWindow(contentRect: CGRect(origin: CGPoint(x: -20_000, y: -20_000), size: size),
                               styleMask: [.borderless], backing: .buffered, defer: false)
        window.contentView = hosting
        window.orderFrontRegardless()
        window.makeKey()
        defer { window.orderOut(nil) }
        try await Task.sleep(for: .milliseconds(700))
        hosting.layoutSubtreeIfNeeded()
        guard let bitmap = hosting.bitmapImageRepForCachingDisplay(in: hosting.bounds) else {
            throw CoreClientError.invalidReply
        }
        hosting.cacheDisplay(in: hosting.bounds, to: bitmap)
        guard let png = bitmap.representation(using: .png, properties: [:]) else { throw CoreClientError.invalidReply }
        return png
    }

    private enum RenderError: LocalizedError {
        case inactive
        var errorDescription: String? { "macOS did not activate the app. Start it with open." }
    }

    private final class KeyWindow: NSWindow {
        override var canBecomeKey: Bool { true }
        override var canBecomeMain: Bool { true }
        // The renderer runs from a terminal, where macOS does not activate it, so the window
        // reports itself key to draw controls as in the active window.
        override var isKeyWindow: Bool { true }
        override var isMainWindow: Bool { true }
    }
}

// The device window, with a sample dialog over it the way a sheet covers the window.
private struct ScreenSnapshot: View {
    let controller: DeviceController
    let dialog: [String: Any]?

    var body: some View {
        ZStack {
            DeviceWindow(controller: controller)
                .environment(\.renderedWheelSlot, wheelSlot)
            if let dialog, let sheet = sheet(dialog) {
                Color.black.opacity(0.5)
                // A sheet takes the window's environment, so it gets the same accent.
                sheet
                    .tint(OnePagePalette.accent)
                    .foregroundStyle(OnePagePalette.text)
                    .clipShape(.rect(cornerRadius: 16))
                    .overlay { RoundedRectangle(cornerRadius: 16).strokeBorder(OnePagePalette.border) }
                    .shadow(color: .black.opacity(0.6), radius: 30, y: 10)
            }
        }
    }

    // A wheel dialog draws the color picker in place of its popover. Slots are 1, 2 (N), and 3.
    private var wheelSlot: WheelSlot? {
        guard dialog?["kind"] as? String == "wheel", let slot = dialog?["slot"] as? Int else { return nil }
        return WheelSlot(rawValue: slot - 1)
    }

    private func sheet(_ dialog: [String: Any]) -> AnyView? {
        switch (dialog["kind"] as? String, controller.screen) {
        case let ("assign", .connected(_, _, mode, settings, _)):
            guard let input = PreviewInput.allCases.first(where: { $0.wireID == dialog["input"] as? String }) else { return nil }
            let preset = mode == .fullKey ? settings.draft.buttonPreset : nil
            let category = AssignmentCategory.allCases.first { String(describing: $0) == dialog["category"] as? String }
            return AnyView(ButtonAssignmentSheet(
                input: input, preset: preset, original: settings.action(for: input, preset: preset ?? 1),
                layout: .current, catalog: settings.buttonCatalog, category: category, onAssign: { _ in }
            ))
        case let ("switch-mode", .connected(_, identity, mode, _, images)):
            guard let image = images.first(where: { $0.mode != mode }) else { return nil }
            return AnyView(RecoveryConfirmation(model: identity.modelName, image: image, purpose: .modeSwitch,
                                                animations: .constant(true)) {})
        case let ("lighting", .connected(_, _, _, settings, _)):
            guard let animation = settings.draft.lightingAnimation else { return nil }
            var edited = animation
            if let presetID = dialog["preset"] as? String,
               let preset = settings.limits.lightingPresets?.first(where: { $0.id == presetID }) {
                edited.wave = preset.animation.wave
                edited.speed = preset.animation.speed
                if preset.animation.usesChannels { edited.channels = preset.animation.channels }
            }
            return AnyView(LightingEditorSheet(
                animation: edited, curves: settings.limits.lightingCurves ?? [], selectedColor: dialog["color"] as? Int ?? 0,
                onSave: { _ in }
            ))
        case ("calibrate", .connected):
            return AnyView(AutoCalibrationSheet(
                actions: CalibrationActions(start: {}, finish: { 0 }, cancel: {}), onUseLevel: { _ in }
            ))
        case let ("recover", .recovery(_, target)):
            return AnyView(RecoveryConfirmation(model: target.model, image: target.defaultImage) {})
        default:
            return nil
        }
    }
}
