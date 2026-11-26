import SwiftUI

enum ProgrammingMode: String, Decodable {
    case fullKey = "key"
    case leftClick = "click"

    var title: String {
        switch self {
        case .fullKey: "Full Key Programming"
        case .leftClick: "Left Click Programming"
        }
    }
}

struct RecoveryFirmware: Decodable, Hashable, Identifiable {
    let modelId: String
    let modelName: String
    let version: Int
    let mode: ProgrammingMode
    let filename: String

    var id: Self { self }
    var displayVersion: String { String(format: "V%03X", version) }
    var title: String { "\(displayVersion) · \(mode.title)" }
}

struct RecoveryTarget {
    let model: String
    let defaultImage: RecoveryFirmware
    let additionalImages: [RecoveryFirmware]

    var images: [RecoveryFirmware] { [defaultImage] + additionalImages }
}

struct CatalogFirmwareRecovery: View {
    let target: RecoveryTarget
    let onRecover: (RecoveryFirmware) -> Void

    @State private var image: RecoveryFirmware
    @State private var showsConfirmation = false

    init(target: RecoveryTarget, onRecover: @escaping (RecoveryFirmware) -> Void) {
        self.target = target
        self.onRecover = onRecover
        _image = State(initialValue: target.defaultImage)
    }

    var body: some View {
        VStack(spacing: 12) {
            RecoveryTargetDetails(model: target.model, image: image) {
                if target.additionalImages.isEmpty {
                    Text(image.title)
                } else {
                    Picker("Firmware", selection: $image) {
                        ForEach(target.images) { option in
                            Text(option.title).tag(option)
                        }
                    }
                    .labelsHidden()
                    .pickerStyle(.menu)
                    .controlSize(.small)
                    .fixedSize()
                }
            }
            .padding(.vertical, 6)

            Button("Recover Firmware…", systemImage: "arrow.clockwise") { showsConfirmation = true }
                .buttonStyle(.borderedProminent)
        }
        .sheet(isPresented: $showsConfirmation) {
            RecoveryConfirmation(model: target.model, image: image) {
                showsConfirmation = false
                onRecover(image)
            }
        }
    }
}

private struct RecoveryTargetDetails<FirmwareValue: View>: View {
    let model: String
    let image: RecoveryFirmware
    @ViewBuilder let firmwareValue: () -> FirmwareValue

    var body: some View {
        VStack(spacing: 8) {
            detailRow("Detected model") { Text(model) }
            detailRow("Firmware", value: firmwareValue)
            detailRow("Image") {
                Text(image.filename).font(.system(size: 11, design: .monospaced))
            }
        }
        .font(.system(size: 13))
        .multilineTextAlignment(.trailing)
        .padding(12)
        .modifier(PanelBackground(fill: OnePagePalette.chromeColor, stroke: OnePagePalette.border, radius: 8))
    }

    private func detailRow<Value: View>(_ label: String, @ViewBuilder value: () -> Value) -> some View {
        HStack(alignment: .firstTextBaseline, spacing: 12) {
            Text(label)
                .foregroundStyle(OnePagePalette.secondaryText)
                .fixedSize(horizontal: true, vertical: false)
            Spacer(minLength: 0)
            value()
        }
    }
}

struct RecoveryConfirmation: View {
    enum Purpose {
        case recovery, modeSwitch
    }

    let model: String
    let image: RecoveryFirmware
    var purpose: Purpose = .recovery
    let onConfirm: () -> Void

    @Environment(\.dismiss) private var dismiss

    var body: some View {
        VStack(alignment: .leading, spacing: 14) {
            Text(purpose == .recovery ? "Restore factory firmware?" : "Switch programming mode?")
                .font(.system(size: 20, weight: .semibold))
                .accessibilityAddTraits(.isHeader)

            RecoveryTargetDetails(model: model, image: image) { Text(image.title) }

            Text(purpose == .recovery
                 ? "Recovery resets the mouse to factory settings. Keep it connected until it restarts."
                 : "Switching modes installs factory firmware and resets mouse settings. Keep the mouse connected until it restarts.")
                .fixedSize(horizontal: false, vertical: true)
                .foregroundStyle(OnePagePalette.secondaryText)

            HStack(spacing: 8) {
                Spacer()
                Button("Cancel") { dismiss() }
                    .keyboardShortcut(.cancelAction)
                Button(purpose == .recovery ? "Restore Firmware" : "Switch Mode", role: .destructive, action: onConfirm)
                    .buttonStyle(.borderedProminent)
            }
        }
        .font(.system(size: 13))
        .padding(24)
        .frame(width: 460)
        .background(OnePagePalette.panel)
        .foregroundStyle(OnePagePalette.text)
    }
}
