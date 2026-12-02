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

    // The fields follow the color and apply typed text on Return. Plain text, since a field
    // bound to the value writes it back on every update.
    @State private var hexText = ""
    @State private var redText = ""
    @State private var greenText = ""
    // The color while a drag runs. Each draft change redraws the whole window, so a drag
    // updates only the picker and commits when it ends.
    @State private var dragged: WheelColor?
    @State private var throttle = DragThrottle()

    private var shown: WheelColor { dragged ?? color }
    // A drag sends an event per mouse report, up to 1000 a second, so the picker redraws at most
    // 60 times a second and keeps the latest color for the commit.
    private var shownBinding: Binding<WheelColor> {
        Binding { throttle.pending ?? dragged ?? color } set: { value in
            throttle.pending = value
            let now = ContinuousClock.now
            guard now - throttle.last >= .milliseconds(16) else { return }
            throttle.last = now
            if dragged != value { dragged = value }
        }
    }

    private func commit() {
        if let pending = throttle.pending {
            dragged = pending
            throttle.pending = nil
        }
        if let dragged {
            color = WheelColor(red: dragged.red.rounded(), green: dragged.green.rounded())
            self.dragged = nil
        }
    }

    private func showText() {
        hexText = shown.hex
        redText = String(Int(shown.red.rounded()))
        greenText = String(Int(shown.green.rounded()))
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

            WheelColorPad(color: shownBinding, size: CGSize(width: Self.width - 28, height: 168), onEnded: commit)

            channel("Red", value: shownBinding.red, text: $redText, tint: Color(rgb: 0xFF3B30))
            channel("Green", value: shownBinding.green, text: $greenText, tint: Color(rgb: 0x34C759))

            HStack(spacing: 8) {
                ForEach(WheelColor.presets, id: \.name) { preset in
                    Button { color = preset.color } label: {
                        Circle()
                            .fill(preset.color.color)
                            .frame(width: 20, height: 20)
                            .overlay {
                                Circle().strokeBorder(preset.color == shown ? .white : .white.opacity(0.2), lineWidth: preset.color == shown ? 2 : 1)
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
        .onAppear(perform: showText)
        .onChange(of: shown) { showText() }
    }

    private func channel(_ name: String, value: Binding<Double>, text: Binding<String>, tint: Color) -> some View {
        HStack(spacing: 10) {
            Text(name)
                .font(.system(size: 12))
                .foregroundStyle(OnePagePalette.secondaryText)
                .frame(width: 40, alignment: .leading)
            Slider(value: value, in: 0...255) { editing in
                if !editing { commit() }
            }
                .tint(tint)
                .controlSize(.small)
            TextField(name, text: text)
                .font(.system(size: 12).monospacedDigit())
                .multilineTextAlignment(.trailing)
                .textFieldStyle(.roundedBorder)
                .frame(width: 46)
                .labelsHidden()
                .onSubmit {
                    if let level = Int(text.wrappedValue.trimmingCharacters(in: .whitespaces)) {
                        value.wrappedValue = Double(min(max(level, 0), 255))
                        commit()
                    }
                    showText()
                }
        }
    }

    private func applyHex() {
        if let parsed = WheelColor(hex: hexText) { color = parsed }
        showText()
    }
}

@MainActor
private final class DragThrottle {
    var last = ContinuousClock.now - .seconds(1)
    var pending: WheelColor?
}

// Red grows to the right and green upwards; the corners are off, red, green, and yellow. The
// size is fixed: in a popover a GeometryReader can report zero width.
struct WheelColorPad: View {
    @Binding var color: WheelColor
    let size: CGSize
    var onEnded: () -> Void = {}

    // Every red and green level, drawn once: blending two gradients on each drag frame kept a core busy.
    private static let square: CGImage = {
        let side = 256
        var pixels = [UInt8](repeating: 255, count: side * side * 4)
        for y in 0..<side {
            for x in 0..<side {
                let index = (y * side + x) * 4
                pixels[index] = UInt8(x)
                pixels[index + 1] = UInt8(255 - y)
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
        CGPoint(x: color.red / 255 * size.width, y: (1 - color.green / 255) * size.height)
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
                    .fill(color.color)
                    .frame(width: 18, height: 18)
                    .overlay { Circle().strokeBorder(.white, lineWidth: 2.5) }
                    .overlay { Circle().strokeBorder(.black.opacity(0.35), lineWidth: 0.5) }
                    .position(point)
            }
            .contentShape(.rect)
            .gesture(DragGesture(minimumDistance: 0).onChanged { drag in
                // One assignment, so the binding sees both channels change together.
                let x = min(max(drag.location.x / size.width, 0), 1)
                let y = min(max(drag.location.y / size.height, 0), 1)
                let picked = WheelColor(red: (Double(x) * 255).rounded(), green: (Double(1 - y) * 255).rounded())
                if picked != color { color = picked }
            }.onEnded { _ in onEnded() })
        }
        .frame(width: size.width, height: size.height)
        .accessibilityElement()
        .accessibilityLabel("Wheel color")
        .accessibilityValue("Red \(Int(color.red)), green \(Int(color.green))")
    }
}
