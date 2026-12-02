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
    // Firmware patches that fit this image.
    let patches: [String]?

    // wheel-color contains smooth-palette, so an image that takes it installs both.
    static let wheelColorPatch = "wheel-color"
    static let smoothPalettePatch = "smooth-palette"
    var animationPatch: String? {
        [Self.wheelColorPatch, Self.smoothPalettePatch].first { patches?.contains($0) == true }
    }
    var supportsAnimations: Bool { animationPatch != nil }
    var supportsWheelColors: Bool { animationPatch == Self.wheelColorPatch }
    var lightingFeatures: String { supportsWheelColors ? "lighting animations and wheel colors" : "lighting animations" }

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

            Button("Recover Firmware", systemImage: "arrow.clockwise") { showsConfirmation = true }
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
        case recovery, modeSwitch, animations
    }

    let model: String
    let image: RecoveryFirmware
    var purpose: Purpose = .recovery
    // Whether to install the lighting animation patch, when the image takes it.
    var animations: Binding<Bool>?
    let onConfirm: () -> Void

    @Environment(\.dismiss) private var dismiss

    private var title: String {
        switch purpose {
        case .recovery: "Restore factory firmware?"
        case .modeSwitch: "Switch programming mode?"
        case .animations: "Install \(image.lightingFeatures)?"
        }
    }

    private var message: String {
        switch purpose {
        case .recovery: "Recovery resets the mouse to factory settings. Keep it connected until it restarts."
        case .modeSwitch:
            "Switching modes installs factory firmware and resets mouse settings. Keep the mouse connected until it restarts."
        case .animations:
            "This installs the same firmware with \(image.lightingFeatures) and resets mouse settings. Keep the mouse connected until it restarts."
        }
    }

    private var confirmation: String {
        switch purpose {
        case .recovery: "Restore Firmware"
        case .modeSwitch: "Switch Mode"
        case .animations: "Install"
        }
    }

    var body: some View {
        VStack(alignment: .leading, spacing: 14) {
            Text(title)
                .font(.system(size: 20, weight: .semibold))
                .accessibilityAddTraits(.isHeader)

            RecoveryTargetDetails(model: model, image: image) { Text(image.title) }

            if let animations, image.supportsAnimations, purpose == .modeSwitch {
                VStack(alignment: .leading, spacing: 4) {
                    Toggle(image.supportsWheelColors ? "Lighting animations and wheel colors" : "Lighting animations", isOn: animations)
                    Text(image.supportsWheelColors
                        ? "Adds the animation presets and editor to the Effect menu, and a color for the scroll wheel. They run on the mouse's processor."
                        : "Adds the animation presets and editor to the Effect menu. The animations run on the mouse's processor.")
                        .font(.system(size: 11))
                        .foregroundStyle(OnePagePalette.secondaryText)
                        .fixedSize(horizontal: false, vertical: true)
                }
            }

            Text(message)
                .fixedSize(horizontal: false, vertical: true)
                .foregroundStyle(OnePagePalette.secondaryText)

            HStack(spacing: 8) {
                Spacer()
                Button("Cancel") { dismiss() }
                    .keyboardShortcut(.cancelAction)
                Button(confirmation, role: .destructive, action: onConfirm)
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
