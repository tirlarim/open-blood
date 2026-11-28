import SwiftUI

struct ButtonAssignmentSheet: View {
    static let width: CGFloat = 572

    let input: PreviewInput
    let preset: Int?
    let original: ButtonAssignment
    let layout: KeyboardLayout
    let catalog: ButtonCatalog
    let onAssign: (ButtonAssignment) -> Void

    @Environment(\.dismiss) private var dismiss
    @State private var category: AssignmentCategory
    @State private var pending: ButtonAssignment?

    init(
        input: PreviewInput, preset: Int?, original: ButtonAssignment,
        layout: KeyboardLayout, catalog: ButtonCatalog, category: AssignmentCategory? = nil,
        onAssign: @escaping (ButtonAssignment) -> Void
    ) {
        self.input = input
        self.preset = preset
        self.original = original
        self.layout = layout
        self.catalog = catalog
        self.onAssign = onAssign
        _category = State(initialValue: category ?? original.category)
        _pending = State(initialValue: original)
    }

    var body: some View {
        VStack(alignment: .leading, spacing: 15) {
            HStack(alignment: .firstTextBaseline) {
                Text("Assign \(input.rawValue)")
                    .font(.system(size: 21, weight: .semibold))
                    .accessibilityAddTraits(.isHeader)
                Spacer()
                if let preset {
                    Text("Profile \(preset)")
                        .font(.caption)
                        .foregroundStyle(OnePagePalette.secondaryText)
                }
            }

            HStack(spacing: 0) {
                categoryList
                Rectangle().fill(OnePagePalette.border).frame(width: 1)
                detail
                    .frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .topLeading)
                    .padding(15)
            }
            .frame(height: 252)
            .modifier(PanelBackground(fill: OnePagePalette.chromeColor, stroke: OnePagePalette.border, radius: 10))

            HStack {
                Button("Restore Default") {
                    choose(input.defaultAction.category)
                    pending = input.defaultAction
                }
                .disabled(pending == input.defaultAction)
                Spacer()
                Button("Cancel") { dismiss() }
                    .keyboardShortcut(.cancelAction)
                Button("Assign") {
                    if let pending { onAssign(pending) }
                    dismiss()
                }
                .buttonStyle(.borderedProminent)
                .keyboardShortcut(.defaultAction)
                .disabled(pending == original || (pending != .presetCycle && pending?.wireAction == nil))
            }
        }
        .padding(20)
        .frame(width: Self.width)
        .background(OnePagePalette.panel)
        .foregroundStyle(OnePagePalette.text)
    }

    private var categoryList: some View {
        VStack(spacing: 3) {
            ForEach(input.categories) { item in
                Button {
                    choose(item)
                } label: {
                    HStack(spacing: 8) {
                        Image(systemName: item.icon)
                            .frame(width: 15)
                            .foregroundStyle(item == category ? OnePagePalette.accent : OnePagePalette.secondaryText)
                        Text(item.rawValue)
                            .fixedSize(horizontal: true, vertical: false)
                        Spacer(minLength: 0)
                    }
                    .font(.system(size: 12, weight: item == category ? .semibold : .medium))
                    .padding(.horizontal, 8)
                    .frame(height: 29)
                    .background(
                        item == category ? OnePagePalette.accent.opacity(0.12) : .clear,
                        in: .rect(cornerRadius: 6)
                    )
                    .contentShape(.rect)
                }
                .buttonStyle(.plain)
                .accessibilityAddTraits(item == category ? .isSelected : [])
            }
            Spacer(minLength: 0)
        }
        .padding(9)
        .frame(width: 189)
    }

    @ViewBuilder
    private var detail: some View {
        switch category {
        case .keyboard:
            VStack(alignment: .leading, spacing: 8) {
                KeyboardAssignmentPane(layout: layout, selection: keyboardSelection) { binding in
                    pending = .keyboard(binding)
                }
                if let keyboardSelection, !keyboardSelection.modifiers.isEmpty {
                    Text("This firmware interface supports one key at a time.")
                        .font(.caption)
                        .foregroundStyle(OnePagePalette.secondaryText)
                }
            }
        case .unassigned:
            VStack(alignment: .leading, spacing: 6) {
                Text("No action").font(.headline)
                Text("This input will do nothing.")
                    .foregroundStyle(OnePagePalette.secondaryText)
            }
        default:
            commandList
        }
    }

    private var commandList: some View {
        VStack(alignment: .leading, spacing: 8) {
            if category == .windowsShortcuts {
                Text("Record Mac shortcuts such as ⌘C in Keyboard.")
                    .font(.caption)
                    .foregroundStyle(OnePagePalette.secondaryText)
                    .fixedSize(horizontal: false, vertical: true)
            }

            ScrollView {
                VStack(spacing: 4) {
                    ForEach(input.commands(in: category, catalog: catalog, allowsPresetCycle: preset != nil)) { command in
                        let assignment = command.assignment
                        let isSelected = pending == assignment
                        Button {
                            pending = assignment
                        } label: {
                            HStack(spacing: 9) {
                                Image(systemName: command.icon)
                                    .font(.system(size: 12, weight: .medium))
                                    .frame(width: 17)
                                    .foregroundStyle(isSelected ? OnePagePalette.accent : OnePagePalette.secondaryText)
                                    .accessibilityHidden(true)
                                Text(command.editorLabel)
                                Spacer()
                                if isSelected {
                                    Image(systemName: "checkmark")
                                        .foregroundStyle(OnePagePalette.accent)
                                        .accessibilityHidden(true)
                                }
                            }
                            .padding(.horizontal, 9)
                            .padding(.vertical, 4)
                            .frame(minHeight: 29)
                            .background(isSelected ? Color.white.opacity(0.08) : .clear, in: .rect(cornerRadius: 5))
                            .contentShape(.rect)
                        }
                        .buttonStyle(.plain)
                        .accessibilityAddTraits(isSelected ? .isSelected : [])
                    }
                }
            }
            .id(category)
        }
    }

    private var keyboardSelection: KeyboardBinding? {
        guard case let .keyboard(binding) = pending else { return nil }
        return binding
    }

    private func choose(_ item: AssignmentCategory) {
        guard category != item else { return }
        category = item
        if item == .unassigned {
            pending = ButtonAssignment.unassigned
        } else {
            pending = original.category == item ? original : nil
        }
    }
}

#Preview("Button assignment") {
    ButtonAssignmentSheet(
        input: .back, preset: 1,
        original: .keyboard(KeyboardBinding(
            key: KeyboardKey(usage: 0x5D), modifiers: [.control, .option, .shift, .command]
        )),
        layout: .current, catalog: .empty, onAssign: { _ in }
    )
    .preferredColorScheme(.dark)
    .tint(OnePagePalette.accent)
}
