import AppKit
import SwiftUI

// The service steps of an automatic sensor calibration.
struct CalibrationActions {
    let start: @MainActor () async throws -> Void
    let finish: @MainActor () async throws -> Int
    let cancel: @MainActor () async -> Void
}

// Measures a sensor calibration level the way WorkShop does: hold the left button on the
// area and move the mouse in a Z, then release. The level goes into the draft.
struct AutoCalibrationSheet: View {
    private enum Phase: Equatable {
        case ready
        case armed
        case measuring
        case finishing
        case result(Int)
        case failed(String)
    }

    let actions: CalibrationActions
    let onUseLevel: (Int) -> Void

    @Environment(\.dismiss) private var dismiss
    @State private var phase: Phase = .ready

    var body: some View {
        VStack(alignment: .leading, spacing: 16) {
            Label {
                Text("Automatic calibration")
            } icon: {
                Image(systemName: "scope")
                    .foregroundStyle(OnePagePalette.accent)
            }
            .font(.system(size: 20, weight: .semibold))
            .accessibilityAddTraits(.isHeader)

            phaseContent
                .frame(maxWidth: .infinity, minHeight: 28, alignment: .leading)

            HStack(spacing: 8) {
                Spacer()
                Button("Cancel") { close() }
                    .keyboardShortcut(.cancelAction)
                    .disabled(phase == .finishing)

                if let primaryAction {
                    Button(primaryAction.title, action: primaryAction.perform)
                        .buttonStyle(.borderedProminent)
                        .tint(OnePagePalette.accent)
                        .keyboardShortcut(.defaultAction)
                }
            }
        }
        .padding(24)
        .frame(width: 420)
        .background(OnePagePalette.panel)
        .foregroundStyle(OnePagePalette.text)
        .onReceive(NotificationCenter.default.publisher(for: NSApplication.didResignActiveNotification)) { _ in
            if phase == .measuring {
                phase = .armed
                Task { await actions.cancel() }
            }
        }
    }

    @ViewBuilder
    private var phaseContent: some View {
        switch phase {
        case .ready:
            Text("Place the mouse on the surface you use. Measuring replaces the calibration level in your unsaved changes.")
                .foregroundStyle(OnePagePalette.secondaryText)
                .fixedSize(horizontal: false, vertical: true)
        case .armed, .measuring, .finishing:
            measurementArea
        case let .result(level):
            VStack(alignment: .leading, spacing: 6) {
                Text("The sensor measured this level for the surface.")
                    .foregroundStyle(OnePagePalette.secondaryText)
                Text("Level \(level)")
                    .font(.system(size: 20, weight: .semibold))
            }
        case let .failed(message):
            Text(message)
                .foregroundStyle(OnePagePalette.accent)
                .fixedSize(horizontal: false, vertical: true)
        }
    }

    private var measurementArea: some View {
        VStack(alignment: .leading, spacing: 9) {
            Text("Hold the left button on the area below and move the mouse in a Z across the surface.")
                .foregroundStyle(OnePagePalette.secondaryText)
                .fixedSize(horizontal: false, vertical: true)

            HStack(spacing: 8) {
                if phase != .armed {
                    ProgressView().controlSize(.small)
                }
                Text(phase == .armed ? "Hold the left button here" : phase == .measuring ? "Measuring…" : "Finishing…")
                    .font(.system(size: 14, weight: .semibold))
            }
            .frame(maxWidth: .infinity, minHeight: 76)
            .modifier(PanelBackground(
                fill: OnePagePalette.chromeColor,
                stroke: phase == .measuring ? OnePagePalette.accent : OnePagePalette.border,
                radius: 8
            ))
            .overlay {
                CalibrationHoldArea { isHeld in
                    if isHeld && phase == .armed {
                        phase = .measuring
                        Task { await start() }
                    } else if !isHeld && phase == .measuring {
                        phase = .finishing
                        Task { await finish() }
                    }
                }
                .accessibilityHidden(true)
            }

            Text("Release before you stop moving.")
                .font(.caption)
                .foregroundStyle(OnePagePalette.secondaryText)
        }
    }

    private var primaryAction: (title: String, perform: () -> Void)? {
        switch phase {
        case .ready:
            ("Start", { phase = .armed })
        case .failed:
            ("Try Again", { phase = .armed })
        case .armed, .measuring, .finishing:
            nil
        case let .result(level):
            ("Use Level", {
                onUseLevel(level)
                dismiss()
            })
        }
    }

    private func start() async {
        do {
            try await actions.start()
        } catch {
            if phase == .measuring || phase == .finishing { phase = .failed(error.localizedDescription) }
        }
    }

    private func finish() async {
        do {
            let level = try await actions.finish()
            if phase == .finishing { phase = .result(level) }
        } catch {
            if phase == .finishing { phase = .failed(error.localizedDescription) }
        }
    }

    private func close() {
        if phase == .measuring {
            Task { await actions.cancel() }
        }
        dismiss()
    }
}

private struct CalibrationHoldArea: NSViewRepresentable {
    let onHoldChanged: (Bool) -> Void

    func makeNSView(context: Context) -> HoldView {
        HoldView()
    }

    func updateNSView(_ view: HoldView, context: Context) {
        view.onHoldChanged = onHoldChanged
    }

    final class HoldView: NSView {
        var onHoldChanged: ((Bool) -> Void)?

        override func mouseDown(with event: NSEvent) { onHoldChanged?(true) }
        override func mouseUp(with event: NSEvent) { onHoldChanged?(false) }
        override func mouseDragged(with event: NSEvent) {}
    }
}
