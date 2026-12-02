import SwiftUI

// The scroll wheel LED has a red and a green die and no blue, so a wheel color is a point on a red × green square.
struct WheelColor: Hashable {
    var red: Double
    var green: Double

    init(red: Double, green: Double) {
        self.red = red
        self.green = green
    }

    init(_ rgb: UInt32) {
        self.init(red: Double((rgb >> 16) & 255), green: Double((rgb >> 8) & 255))
    }

    init?(hex: String) {
        var text = hex.trimmingCharacters(in: .whitespaces)
        if text.hasPrefix("#") { text.removeFirst() }
        guard text.count == 6 || text.count == 4, let value = UInt32(text, radix: 16) else { return nil }
        if text.count == 6 {
            guard value & 0xFF == 0 else { return nil }
            self.init(value)
        } else {
            self.init(value << 8)
        }
    }

    var color: Color { Color(red: red / 255, green: green / 255, blue: 0) }
    var hex: String { String(format: "%02X%02X00", Int(red.rounded()), Int(green.rounded())) }
    // lighting.setWheelColors and lighting.get use lowercase RRGG00.
    var wireHex: String { hex.lowercased() }

    static let stock = [WheelColor(0xFF0000), WheelColor(0x00FF00), WheelColor(0xFFFF00)]
    static let presets: [(name: String, color: WheelColor)] = [
        ("Red", WheelColor(0xFF0000)),
        ("Orange", WheelColor(0xFF4000)),
        ("Amber", WheelColor(0xFF9000)),
        ("Yellow", WheelColor(0xFFFF00)),
        ("Lime", WheelColor(0x90FF00)),
        ("Green", WheelColor(0x00FF00)),
    ]
}

// Left Click Programming shows one color per click mode of the 1, N, and 3 buttons. Full Key Programming always shows slot 1.
enum WheelSlot: Int, CaseIterable, Identifiable {
    case one, n, three

    var id: Self { self }
    var button: String { ["1", "N", "3"][rawValue] }
}

struct WheelSwatch: View {
    static let height: CGFloat = 26

    let color: WheelColor
    var label: String?
    var selected = false

    var body: some View {
        HStack(spacing: 7) {
            Circle()
                .fill(color.color)
                .frame(width: 13, height: 13)
                .overlay { Circle().strokeBorder(.white.opacity(0.3)) }
                .shadow(color: color.color.opacity(0.6), radius: 4)
            if let label {
                Text(label)
                    .font(.system(size: 12, weight: .semibold))
                    .foregroundStyle(OnePagePalette.text)
            }
            Text(color.hex)
                .font(.system(size: 11, design: .monospaced))
                .foregroundStyle(OnePagePalette.secondaryText)
        }
        .padding(.horizontal, 9)
        .frame(height: Self.height)
        .background(.white.opacity(selected ? 0.12 : 0.06), in: .rect(cornerRadius: 7))
        .overlay {
            RoundedRectangle(cornerRadius: 7)
                .strokeBorder(selected ? OnePagePalette.accent : .white.opacity(0.08))
        }
        .contentShape(.rect)
    }
}

extension EnvironmentValues {
    // Screen renders draw this slot's picker over the panel, since a popover is a window of its own.
    @Entry var renderedWheelSlot: WheelSlot?
}

// The Wheel row of the Lighting panel.
struct WheelColorRow: View {
    @Binding var colors: [WheelColor]
    let mode: ProgrammingMode
    let labelWidth: CGFloat

    @State private var editing: WheelSlot?
    @Environment(\.renderedWheelSlot) private var renderedSlot

    var body: some View {
        HStack(spacing: 12) {
            Text("Wheel")
                .font(.system(size: 12))
                .foregroundStyle(OnePagePalette.secondaryText)
                .frame(width: labelWidth, alignment: .leading)

            HStack(spacing: 6) {
                ForEach(slots) { slot in
                    Button { editing = slot } label: {
                        WheelSwatch(
                            color: colors[slot.rawValue],
                            label: mode == .leftClick ? slot.button : nil,
                            selected: (editing ?? renderedSlot) == slot
                        )
                    }
                    .buttonStyle(.plain)
                    .help(mode == .leftClick ? "Wheel color in click mode \(slot.button)" : "Wheel color")
                    .popover(isPresented: binding(for: slot), arrowEdge: .bottom) { picker(for: slot) }
                    .overlay(alignment: .bottom) {
                        if renderedSlot == slot {
                            picker(for: slot)
                                .background(Color(rgb: 0x2A2A2E), in: .rect(cornerRadius: 10))
                                .overlay { RoundedRectangle(cornerRadius: 10).strokeBorder(OnePagePalette.border) }
                                .shadow(color: .black.opacity(0.6), radius: 18, y: 6)
                                .fixedSize()
                                .offset(y: -(WheelSwatch.height + 8))
                        }
                    }
                    .zIndex(renderedSlot == slot ? 1 : 0)
                }
            }
            Spacer()
        }
    }

    private func picker(for slot: WheelSlot) -> some View {
        WheelColorPicker(title: title(for: slot), stock: WheelColor.stock[slot.rawValue], color: $colors[slot.rawValue])
    }

    private var slots: [WheelSlot] { mode == .leftClick ? WheelSlot.allCases : [.one] }

    private func title(for slot: WheelSlot) -> String {
        mode == .leftClick ? "Wheel · Click mode \(slot.button)" : "Wheel"
    }

    private func binding(for slot: WheelSlot) -> Binding<Bool> {
        Binding { editing == slot } set: { if !$0 { editing = nil } }
    }
}

struct WheelColorPicker: View {
    static let width: CGFloat = 296

    let title: String
    let stock: WheelColor
    @Binding var color: WheelColor

    // Typed text applies on Return; otherwise the field shows the color.
    @State private var hexText = ""

    // A drag keeps its value in the square or the slider row it moves, so a frame redraws only that
    // view. The rest of the picker, its text fields, and the draft follow when the drag ends.
    private func commit(_ value: WheelColor) {
        let rounded = WheelColor(red: value.red.rounded(), green: value.green.rounded())
        if rounded != color { color = rounded }
    }

    var body: some View {
        VStack(alignment: .leading, spacing: 12) {
            HStack(spacing: 8) {
                Text(title)
                    .font(.system(size: 13, weight: .semibold))
                Spacer()
                TextField("RRGG00", text: $hexText)
                    .font(.system(size: 12, design: .monospaced))
                    .textFieldStyle(.roundedBorder)
                    .frame(width: 74)
                    .onSubmit(applyHex)
            }

            WheelColorPad(color: color, size: CGSize(width: Self.width - 28, height: 168), onCommit: commit)

            WheelChannelRow(name: "Red", value: color.red, tint: Color(rgb: 0xFF3B30)) {
                commit(WheelColor(red: $0, green: color.green))
            }
            WheelChannelRow(name: "Green", value: color.green, tint: Color(rgb: 0x34C759)) {
                commit(WheelColor(red: color.red, green: $0))
            }

            HStack(spacing: 8) {
                ForEach(WheelColor.presets, id: \.name) { preset in
                    Button { color = preset.color } label: {
                        Circle()
                            .fill(preset.color.color)
                            .frame(width: 20, height: 20)
                            .overlay {
                                Circle().strokeBorder(preset.color == color ? .white : .white.opacity(0.2), lineWidth: preset.color == color ? 2 : 1)
                            }
                    }
                    .buttonStyle(.plain)
                    .help(preset.name)
                    .accessibilityLabel(preset.name)
                }
                Spacer()
                Button("Stock") { color = stock }
                    .controlSize(.small)
                    .disabled(color == stock)
                    .help("The color the stock firmware shows: \(stock.hex)")
            }

            Text("The wheel has red and green LEDs only. Brightness dims it with the rest of the mouse.")
                .font(.system(size: 11))
                .foregroundStyle(OnePagePalette.secondaryText)
                .fixedSize(horizontal: false, vertical: true)
        }
        .padding(14)
        .frame(width: Self.width)
        .onAppear { hexText = color.hex }
        .onChange(of: color) { hexText = color.hex }
    }

    private func applyHex() {
        if let parsed = WheelColor(hex: hexText) { color = parsed }
        hexText = color.hex
    }
}

// One channel's slider and level field. The slider's value stays here while it moves.
private struct WheelChannelRow: View {
    let name: String
    let value: Double
    let tint: Color
    let onCommit: (Double) -> Void

    @State private var live: Double?
    @State private var text = ""

    var body: some View {
        HStack(spacing: 10) {
            Text(name)
                .font(.system(size: 12))
                .foregroundStyle(OnePagePalette.secondaryText)
                .frame(width: 40, alignment: .leading)
            Slider(value: Binding { live ?? value } set: { live = $0 }, in: 0...255) { editing in
                if !editing, let live {
                    self.live = nil
                    onCommit(live)
                }
            }
            .tint(tint)
            .controlSize(.small)
            TextField(name, text: $text)
                .font(.system(size: 12).monospacedDigit())
                .multilineTextAlignment(.trailing)
                .textFieldStyle(.roundedBorder)
                .frame(width: 46)
                .labelsHidden()
                .onSubmit {
                    if let level = Int(text.trimmingCharacters(in: .whitespaces)) {
                        onCommit(Double(min(max(level, 0), 255)))
                    }
                    text = String(Int(value.rounded()))
                }
        }
        .onAppear { text = String(Int(value.rounded())) }
        .onChange(of: value) { text = String(Int(value.rounded())) }
    }
}

// Green grows to the right, along the longer side, since the eye tells green shades apart best,
// and red grows upwards; the corners are off, green, red, and yellow. The
// thumb's position during a drag stays here, so a drag redraws only the square.
struct WheelColorPad: View {
    let color: WheelColor
    let size: CGSize
    var onCommit: (WheelColor) -> Void = { _ in }

    @State private var live: WheelColor?

    private var shown: WheelColor { live ?? color }

    // Every red and green level, drawn once: blending two gradients on each drag frame kept a core busy.
    private static let square: CGImage = {
        let side = 256
        var pixels = [UInt8](repeating: 255, count: side * side * 4)
        for y in 0..<side {
            for x in 0..<side {
                let index = (y * side + x) * 4
                pixels[index] = UInt8(255 - y)
                pixels[index + 1] = UInt8(x)
                pixels[index + 2] = 0
            }
        }
        let provider = CGDataProvider(data: Data(pixels) as CFData)!
        return CGImage(
            width: side, height: side, bitsPerComponent: 8, bitsPerPixel: 32, bytesPerRow: side * 4,
            space: CGColorSpace(name: CGColorSpace.sRGB)!, bitmapInfo: CGBitmapInfo(rawValue: CGImageAlphaInfo.noneSkipLast.rawValue),
            provider: provider, decode: nil, shouldInterpolate: true, intent: .defaultIntent
        )!
    }()

    private var point: CGPoint {
        CGPoint(x: shown.green / 255 * size.width, y: (1 - shown.red / 255) * size.height)
    }

    var body: some View {
        Group {
            ZStack(alignment: .topLeading) {
                Image(decorative: Self.square, scale: 1)
                    .resizable()
                    .interpolation(.high)
                    .clipShape(.rect(cornerRadius: 8))
                .overlay { RoundedRectangle(cornerRadius: 8).strokeBorder(.white.opacity(0.12)) }

                Circle()
                    .fill(shown.color)
                    .frame(width: 18, height: 18)
                    .overlay { Circle().strokeBorder(.white, lineWidth: 2.5) }
                    .overlay { Circle().strokeBorder(.black.opacity(0.35), lineWidth: 0.5) }
                    .position(point)
            }
            .contentShape(.rect)
            .gesture(DragGesture(minimumDistance: 0).onChanged { drag in
                let x = min(max(drag.location.x / size.width, 0), 1)
                let y = min(max(drag.location.y / size.height, 0), 1)
                let picked = WheelColor(red: (Double(1 - y) * 255).rounded(), green: (Double(x) * 255).rounded())
                if picked != shown { live = picked }
            }.onEnded { _ in
                if let live {
                    self.live = nil
                    onCommit(live)
                }
            })
        }
        .frame(width: size.width, height: size.height)
        .accessibilityElement()
        .accessibilityLabel("Wheel color")
        .accessibilityValue("Red \(Int(shown.red)), green \(Int(shown.green))")
    }
}
