import AppKit
import SwiftUI

struct KeyboardAssignmentPane: View {
    let layout: KeyboardLayout
    let selection: KeyboardBinding?
    let onSelect: (KeyboardBinding) -> Void

    @State private var monitor: Any?
    @State private var pendingBinding: KeyboardBinding?
    @State private var standaloneModifier: KeyboardKey?
    @State private var heldModifiers: KeyboardModifiers = []
    @State private var heldKeys: Set<UInt16> = []
    @State private var feedback: String?

    private var isRecording: Bool { monitor != nil }

    var body: some View {
        VStack(alignment: .leading, spacing: 10) {
            Text("Keyboard").font(.headline)

            Button {
                if isRecording {
                    stopRecording()
                } else {
                    startRecording()
                }
            } label: {
                HStack(spacing: 10) {
                    Image(systemName: "keyboard")
                        .foregroundStyle(OnePagePalette.accent)
                        .accessibilityHidden(true)
                    Text(recordingLabel)
                        .font(.system(size: 14, weight: .semibold))
                        .lineLimit(1)
                    Spacer(minLength: 0)
                    if isRecording {
                        Text("Stop")
                            .font(.caption)
                            .foregroundStyle(OnePagePalette.secondaryText)
                    } else if selection != nil {
                        Label("Record", systemImage: "pencil")
                            .font(.caption)
                            .foregroundStyle(OnePagePalette.secondaryText)
                    }
                }
                .padding(10)
                .modifier(PanelBackground(
                    fill: OnePagePalette.panel,
                    stroke: isRecording ? OnePagePalette.accent : OnePagePalette.border,
                    radius: 7
                ))
                .contentShape(.rect)
            }
            .buttonStyle(.plain)
            .accessibilityLabel(isRecording ? "Stop recording" : "Record a key or shortcut")
            .accessibilityValue(selection?.label(in: layout) ?? "")

            Text(feedback ?? "Record a key with its modifiers, or adjust them below.")
                .font(.caption)
                .foregroundStyle(OnePagePalette.secondaryText)
                .fixedSize(horizontal: false, vertical: true)
                .accessibilityAddTraits(feedback == nil ? [] : .updatesFrequently)

            modifierControls

            Menu("Special keys") {
                ForEach(KeyboardKey.specialKeys) { item in
                    Button(item.title) {
                        onSelect(KeyboardBinding(key: item.key, modifiers: selection?.modifiers ?? []))
                    }
                }
            }
            .menuStyle(.borderlessButton)
            .fixedSize()
            .disabled(isRecording)
        }
        .onDisappear(perform: stopRecording)
        .onReceive(NotificationCenter.default.publisher(for: NSWindow.didResignKeyNotification)) { _ in
            stopRecording()
        }
    }

    private var recordingLabel: String {
        if isRecording { return "Press a key or shortcut…" }
        return selection?.label(in: layout) ?? "Record a key or shortcut"
    }

    private var modifierControls: some View {
        VStack(alignment: .leading, spacing: 5) {
            Text("Modifiers")
                .font(.caption)
                .foregroundStyle(OnePagePalette.secondaryText)

            HStack(spacing: 5) {
                ForEach(KeyboardModifiers.choices) { choice in
                    let isOn = modifierState(choice.modifier)
                    Toggle("\(choice.symbol) \(choice.title)", isOn: isOn)
                        .toggleStyle(.button)
                        .controlSize(.small)
                        .overlay {
                            if isOn.wrappedValue {
                                RoundedRectangle(cornerRadius: 6)
                                    .strokeBorder(OnePagePalette.accent)
                                    .allowsHitTesting(false)
                            }
                        }
                        .accessibilityLabel(choice.accessibilityName)
                }
            }
            .disabled(isRecording || selection == nil || selection?.key.isModifier == true)
        }
    }

    private func modifierState(_ modifier: KeyboardModifiers) -> Binding<Bool> {
        Binding {
            selection?.modifiers.contains(modifier) ?? false
        } set: { enabled in
            guard var binding = selection else { return }
            if enabled {
                binding.modifiers.insert(modifier)
            } else {
                binding.modifiers.remove(modifier)
            }
            onSelect(binding)
        }
    }

    private func startRecording() {
        guard monitor == nil, let window = NSApp.keyWindow else { return }
        heldModifiers = KeyboardModifiers(flags: NSEvent.modifierFlags)
        monitor = NSEvent.addLocalMonitorForEvents(matching: [.keyDown, .keyUp, .flagsChanged]) { [weak window] event in
            guard let window, (event.window ?? NSApp.keyWindow) === window else { return event }
            process(event)
            return nil
        }
    }

    private func stopRecording() {
        if let monitor { NSEvent.removeMonitor(monitor) }
        monitor = nil
        pendingBinding = nil
        standaloneModifier = nil
        heldModifiers = []
        heldKeys = []
        feedback = nil
    }

    private func process(_ event: NSEvent) {
        let modifiers = KeyboardModifiers(flags: event.modifierFlags)
        let captured = KeyboardKey.capture(event)

        switch event.type {
        case .keyDown:
            guard !event.isARepeat, heldKeys.insert(event.keyCode).inserted else { return }
            standaloneModifier = nil
            pendingBinding = nil
            guard heldKeys.count == 1 else {
                feedback = "Use one main key with any modifiers."
                return
            }
            guard let captured else {
                feedback = "This key is unavailable. Try another key or choose Special keys."
                return
            }
            feedback = nil
            pendingBinding = KeyboardBinding(key: captured, modifiers: modifiers)

        case .keyUp:
            heldKeys.remove(event.keyCode)
            if let pendingBinding, captured == pendingBinding.key { finish(with: pendingBinding) }

        case .flagsChanged:
            let hadNoModifiers = heldModifiers.isEmpty
            heldModifiers = modifiers
            guard heldKeys.isEmpty, let captured else { return }

            if captured.usage == 0x39, modifiers.isEmpty {
                finish(with: KeyboardBinding(key: captured))
            } else if captured.isModifier {
                if modifiers.isEmpty, captured == standaloneModifier {
                    finish(with: KeyboardBinding(key: captured))
                } else {
                    standaloneModifier = hadNoModifiers && modifiers.rawValue.nonzeroBitCount == 1 ? captured : nil
                }
            }

        default:
            break
        }
    }

    private func finish(with binding: KeyboardBinding) {
        stopRecording()
        onSelect(binding)
    }
}
