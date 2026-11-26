import SwiftUI

struct PresetEditor: View {
    @Bindable var settings: ResolutionSettings

    var body: some View {
        VStack(alignment: .leading, spacing: 10) {
            HStack {
                Text("Preset \(settings.selected)").font(.system(size: 16, weight: .semibold))
                Spacer()
                if settings.writable, settings.selectedPreset?.axes != nil {
                    Toggle("Link X/Y", isOn: linked).toggleStyle(.switch).controlSize(.small)
                }
            }
            if let axes = settings.selectedPreset?.axes, settings.writable {
                axisSlider(linked.wrappedValue ? "X/Y" : "X", value: Binding {
                    settings.selectedPreset?.axes?.x ?? axes.x
                } set: { x in
                    settings.updateAxes(.init(x: x, y: linked.wrappedValue ? x : settings.selectedPreset?.axes?.y ?? axes.y))
                })
                if !linked.wrappedValue {
                    axisSlider("Y", value: Binding {
                        settings.selectedPreset?.axes?.y ?? axes.y
                    } set: { y in
                        settings.updateAxes(.init(x: settings.selectedPreset?.axes?.x ?? axes.x, y: y))
                    })
                }
            }

            HStack(spacing: 8) {
                Text("\(settings.selectedPreset?.display ?? "—") CPI")
                    .font(.system(size: 13, weight: .semibold, design: .monospaced))
                Spacer(minLength: 4)
                Button("Make active") { settings.makeActive() }
                    .disabled(settings.selectedPreset?.enabled == false ||
                              (settings.active == settings.selected && (!settings.writable || settings.startup == settings.selected)))
            }
            .controlSize(.small)
        }
    }

    private func axisSlider(_ label: String, value: Binding<Double>) -> some View {
        Slider(value: value, in: Double(settings.limits.min)...Double(settings.limits.max),
               step: Double(settings.limits.step ?? 1)) {
            Text(label)
        } minimumValueLabel: {
            Text(settings.limits.min.formatted()).foregroundStyle(.secondary)
        } maximumValueLabel: {
            Text(settings.limits.max.formatted()).foregroundStyle(.secondary)
        }
        .font(.caption)
    }

    private var linked: Binding<Bool> {
        Binding {
            guard let axes = settings.selectedPreset?.axes else { return false }
            return !settings.unlinkedPresets.contains(settings.selected) && axes.x == axes.y
        } set: { enabled in
            guard let axes = settings.selectedPreset?.axes else { return }
            if enabled {
                settings.unlinkedPresets.remove(settings.selected)
                settings.updateAxes(.init(x: axes.x, y: axes.x))
            } else {
                settings.unlinkedPresets.insert(settings.selected)
            }
        }
    }
}

struct ApplyBar: View {
    let hasChanges: Bool
    let isBusy: Bool
    let accent: Color
    let foreground: Color
    let inactiveAppearance: (background: Color, foreground: Color)?
    let onRevert: () -> Void
    let onApply: () -> Void

    init(
        hasChanges: Bool,
        isBusy: Bool,
        accent: Color,
        foreground: Color = .white,
        inactiveAppearance: (background: Color, foreground: Color)? = nil,
        onRevert: @escaping () -> Void,
        onApply: @escaping () -> Void
    ) {
        self.hasChanges = hasChanges
        self.isBusy = isBusy
        self.accent = accent
        self.foreground = foreground
        self.inactiveAppearance = inactiveAppearance
        self.onRevert = onRevert
        self.onApply = onApply
    }

    var body: some View {
        let canApply = hasChanges && !isBusy
        HStack(spacing: 10) {
            if isBusy {
                ProgressView().controlSize(.small)
                    .accessibilityLabel("Working with the mouse")
            }
            if hasChanges {
                Label {
                    Text("Unsaved changes")
                        .foregroundStyle(.secondary)
                } icon: {
                    Image(systemName: "circle.fill")
                        .foregroundStyle(accent)
                }
                .font(.system(size: 11, weight: .medium))
            }
            Spacer()
            Button("Revert", action: onRevert)
                .disabled(!hasChanges)
            Button(action: onApply) {
                Text("Apply changes")
                    .font(.system(size: 12, weight: .semibold))
                    .foregroundStyle(canApply ? foreground : inactiveAppearance?.foreground ?? foreground)
                    .padding(.horizontal, 13)
                    .padding(.vertical, 7)
                    .background(
                        canApply ? accent : inactiveAppearance?.background ?? accent,
                        in: .rect(cornerRadius: 6)
                    )
            }
            .buttonStyle(.plain)
            .keyboardShortcut(.defaultAction)
            .disabled(!canApply)
            .opacity(canApply || inactiveAppearance != nil ? 1 : 0.56)
        }
        .controlSize(.regular)
    }
}

struct PanelBackground: ViewModifier {
    var fill: Color
    var stroke: Color
    var radius: CGFloat = 12

    func body(content: Content) -> some View {
        content
            .background(fill, in: .rect(cornerRadius: radius))
            .overlay {
                RoundedRectangle(cornerRadius: radius).strokeBorder(stroke)
                    .allowsHitTesting(false)
            }
    }
}
