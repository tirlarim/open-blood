import SwiftUI

// The lighting animation as three channel graphs over time. Palette mode edits the seven colors, one point per
// color in each graph; channel mode edits each channel's curve with handles.
struct LightingEditorSheet: View {
    static let width: CGFloat = 840
    static let sideWidth: CGFloat = 190
    static let plotLeading: CGFloat = 26
    static let plotTrailing: CGFloat = 10
    static let channelNames = ["Red", "Green", "Blue"]
    static let channelColors = [Color(rgb: 0xFF453A), Color(rgb: 0x32D74B), Color(rgb: 0x0A84FF)]
    static let paletteWaves = ["fade", "sine", "log", "steps", "sawtooth"]

    let curves: [String]
    let onSave: (LightingAnimation) -> Void

    @Environment(\.dismiss) private var dismiss
    @State private var animation: LightingAnimation
    @State private var selectedColor = 0
    // The time window stays put while a handle is dragged.
    @State private var frozenSpan: Double?
    private let original: LightingAnimation

    init(
        animation: LightingAnimation, curves: [String], selectedColor: Int = 0, onSave: @escaping (LightingAnimation) -> Void
    ) {
        self.curves = curves
        self.onSave = onSave
        original = animation
        _animation = State(initialValue: animation)
        _selectedColor = State(initialValue: selectedColor)
    }

    private var span: Double { frozenSpan ?? animation.span }

    var body: some View {
        VStack(alignment: .leading, spacing: 14) {
            HStack(alignment: .center, spacing: 12) {
                VStack(alignment: .leading, spacing: 3) {
                    Text("Lighting Animation")
                        .font(.system(size: 21, weight: .semibold))
                        .accessibilityAddTraits(.isHeader)
                    Text(animation.usesChannels
                         ? "Drag ○ to set the range and cycle length, ◆ to shift a curve in time."
                         : "Drag a point to change one channel of a color, or click a color to pick it.")
                        .font(.system(size: 11))
                        .foregroundStyle(OnePagePalette.secondaryText)
                }
                Spacer()
                Picker("Mode", selection: mode) {
                    Text("Palette").tag(false)
                    Text("Channels").tag(true)
                }
                .pickerStyle(.segmented)
                .labelsHidden()
                .fixedSize()
            }

            if !animation.usesChannels { paletteHeader }

            VStack(spacing: 8) {
                ForEach(0..<3, id: \.self) { channel in
                    channelCard(channel)
                }
            }

            HStack(spacing: 12) {
                VStack(alignment: .leading, spacing: 2) {
                    Text("Mixed color").font(.system(size: 12, weight: .semibold))
                    Text("Rear-centre LED").font(.system(size: 10)).foregroundStyle(OnePagePalette.secondaryText)
                }
                .frame(width: Self.sideWidth, alignment: .leading)
                LightingColorStrip(animation: animation, span: span, leading: Self.plotLeading, trailing: Self.plotTrailing)
                    .frame(height: 22)
            }
            .padding(.horizontal, 10)

            Divider()

            HStack(spacing: 12) {
                Text("Speed")
                    .font(.system(size: 12))
                    .foregroundStyle(OnePagePalette.secondaryText)
                Slider(value: speedPosition, in: 1...Double(LightingAnimation.speedOrder.count), step: 1)
                    .controlSize(.small)
                    .frame(width: 220)
                    .accessibilityLabel("Speed")
                Text("\(Int(speedPosition.wrappedValue)) of \(LightingAnimation.speedOrder.count)")
                    .font(.system(size: 12, weight: .semibold))
                    .monospacedDigit()
                Spacer()
                Button("Cancel") { dismiss() }
                    .keyboardShortcut(.cancelAction)
                Button("Use Animation") {
                    onSave(animation)
                    dismiss()
                }
                .buttonStyle(.borderedProminent)
                .keyboardShortcut(.defaultAction)
                .disabled(animation == original)
            }
        }
        .padding(20)
        .frame(width: Self.width)
        .background(OnePagePalette.panel)
        .foregroundStyle(OnePagePalette.text)
    }

    private var mode: Binding<Bool> {
        Binding { animation.usesChannels } set: { animation.wave = $0 ? LightingAnimation.channelWave : LightingAnimation.fade }
    }

    private var speedPosition: Binding<Double> {
        Binding {
            Double((LightingAnimation.speedOrder.firstIndex(of: animation.speed) ?? 1) + 1)
        } set: { position in
            let index = min(max(Int(position.rounded()) - 1, 0), LightingAnimation.speedOrder.count - 1)
            animation.speed = LightingAnimation.speedOrder[index]
        }
    }

    // MARK: Palette

    private var paletteHeader: some View {
        VStack(alignment: .leading, spacing: 10) {
            HStack(spacing: 12) {
                VStack(alignment: .leading, spacing: 6) {
                    Text("Colors").font(.system(size: 12, weight: .semibold))
                    HStack(spacing: 6) {
                        Text("Color \(selectedColor + 1)")
                            .font(.system(size: 11))
                            .foregroundStyle(OnePagePalette.secondaryText)
                        TextField("Hex", text: hexText)
                            .textFieldStyle(.roundedBorder)
                            .controlSize(.small)
                            .font(.system(size: 11).monospaced())
                            .frame(width: 70)
                        ColorPicker("Color \(selectedColor + 1)", selection: paletteColor, supportsOpacity: false)
                            .labelsHidden()
                            .controlSize(.small)
                    }
                }
                .frame(width: Self.sideWidth, alignment: .leading)
                GeometryReader { geometry in
                    let width = geometry.size.width - Self.plotLeading - Self.plotTrailing
                    let step = width / CGFloat(animation.palette.count)
                    ForEach(animation.palette.indices, id: \.self) { index in
                        let selected = index == selectedColor
                        Button {
                            selectedColor = index
                        } label: {
                            VStack(spacing: 3) {
                                RoundedRectangle(cornerRadius: 6)
                                    .fill(Color(hex: animation.palette[index]))
                                    .frame(width: 34, height: 24)
                                    .overlay {
                                        RoundedRectangle(cornerRadius: 6)
                                            .strokeBorder(selected ? Color.white : .white.opacity(0.25), lineWidth: selected ? 2 : 1)
                                    }
                                Text("\(index + 1)")
                                    .font(.system(size: 10, weight: selected ? .bold : .regular))
                                    .foregroundStyle(selected ? OnePagePalette.text : OnePagePalette.secondaryText)
                            }
                        }
                        .buttonStyle(.plain)
                        .accessibilityLabel("Color \(index + 1)")
                        .accessibilityAddTraits(selected ? .isSelected : [])
                        .position(x: Self.plotLeading + step * CGFloat(index), y: 22)
                    }
                }
                .frame(height: 44)
            }
            .padding(.horizontal, 10)
            HStack(spacing: 12) {
                Text("Between colors")
                    .font(.system(size: 12))
                    .foregroundStyle(OnePagePalette.secondaryText)
                    .frame(width: Self.sideWidth, alignment: .leading)
                Picker("Between colors", selection: $animation.wave) {
                    ForEach(Self.paletteWaves, id: \.self) { Text($0.capitalized).tag($0) }
                }
                .pickerStyle(.segmented)
                .labelsHidden()
                .fixedSize()
                Spacer()
            }
            .padding(.horizontal, 10)
        }
    }

    private var hexText: Binding<String> {
        Binding {
            animation.palette[selectedColor].uppercased()
        } set: { text in
            let hex = text.trimmingCharacters(in: CharacterSet(charactersIn: "# ")).lowercased()
            if hex.count == 6, UInt32(hex, radix: 16) != nil { animation.palette[selectedColor] = hex }
        }
    }

    private var paletteColor: Binding<Color> {
        Binding { Color(hex: animation.palette[selectedColor]) } set: { animation.palette[selectedColor] = $0.hex }
    }

    private func setComponent(_ value: Int, color: Int, channel: Int) {
        var rgb = Int(animation.palette[color], radix: 16) ?? 0
        let shift = 16 - 8 * channel
        rgb = rgb & ~(255 << shift) | min(max(value, 0), 255) << shift
        animation.palette[color] = String(format: "%06x", rgb)
    }

    // MARK: Channels

    private func channelCard(_ channel: Int) -> some View {
        HStack(alignment: .top, spacing: 12) {
            VStack(alignment: .leading, spacing: 6) {
                HStack(spacing: 6) {
                    Circle().fill(Self.channelColors[channel]).frame(width: 9, height: 9)
                    Text(Self.channelNames[channel]).font(.system(size: 13, weight: .semibold))
                    Spacer()
                    if animation.usesChannels {
                        Picker("\(Self.channelNames[channel]) curve", selection: $animation.channels[channel].curve) {
                            ForEach(curves, id: \.self) { Text($0.capitalized).tag($0) }
                        }
                        .labelsHidden()
                        .controlSize(.small)
                        .frame(width: 100)
                    }
                }
                if animation.usesChannels {
                    channelFields(channel)
                } else {
                    numberField("Color \(selectedColor + 1)", value: Binding {
                        Int(animation.component(selectedColor, channel))
                    } set: {
                        setComponent($0, color: selectedColor, channel: channel)
                    }, range: 0...255)
                }
            }
            .frame(width: Self.sideWidth, alignment: .leading)

            ChannelGraph(
                animation: $animation, channel: channel, span: span, selectedColor: $selectedColor,
                color: Self.channelColors[channel], frozenSpan: $frozenSpan
            )
            .frame(height: animation.usesChannels ? 118 : 104)
        }
        .padding(10)
        .modifier(PanelBackground(fill: OnePagePalette.chromeColor, stroke: OnePagePalette.border, radius: 9))
    }

    @ViewBuilder
    private func channelFields(_ channel: Int) -> some View {
        let settings = animation.channels[channel]
        if settings.curve == "constant" {
            numberField("Level", value: Binding {
                settings.high
            } set: {
                animation.channels[channel].high = $0
                animation.channels[channel].low = $0
            }, range: 0...255)
            Text("A constant channel has no cycle.")
                .font(.system(size: 10))
                .foregroundStyle(OnePagePalette.secondaryText)
        } else {
            HStack(spacing: 6) {
                label("Cycle")
                TextField("Cycle", value: Binding {
                    settings.speed == 0 ? 0 : (settings.cycleBreaths * 10).rounded() / 10
                } set: { breaths in
                    animation.channels[channel].speed = breaths <= 0 ? 0 : min(max(Int((128 / breaths).rounded()), 1), 255)
                }, format: .number)
                .textFieldStyle(.roundedBorder)
                .controlSize(.small)
                .frame(width: 52)
                Text(settings.speed == 0 ? "still" : "breaths")
                    .font(.system(size: 11))
                    .foregroundStyle(OnePagePalette.secondaryText)
                    .frame(width: 40, alignment: .leading)
                // A longer cycle is a smaller speed.
                Stepper("Cycle", value: Binding { 255 - settings.speed } set: { animation.channels[channel].speed = 255 - $0 },
                        in: 0...255)
                    .labelsHidden()
                    .controlSize(.mini)
            }
            numberField("Shift", value: Binding {
                Int((Double(settings.phase) * 360 / 256).rounded())
            } set: { degrees in
                animation.channels[channel].phase = Int((Double((degrees % 360 + 360) % 360) * 256 / 360).rounded()) & 255
            }, range: -360...720, step: 15, unit: "°")
            HStack(spacing: 6) {
                label("Range")
                rangeField(channel, \.low)
                Text("–").foregroundStyle(OnePagePalette.secondaryText)
                rangeField(channel, \.high)
            }
        }
    }

    private func label(_ title: String) -> some View {
        Text(title)
            .font(.system(size: 11))
            .foregroundStyle(OnePagePalette.secondaryText)
            .frame(width: 40, alignment: .leading)
    }

    private func numberField(_ title: String, value: Binding<Int>, range: ClosedRange<Int>, step: Int = 1, unit: String = "") -> some View {
        HStack(spacing: 6) {
            label(title)
            TextField(title, value: value, format: .number)
                .textFieldStyle(.roundedBorder)
                .controlSize(.small)
                .frame(width: 52)
            Text(unit)
                .font(.system(size: 11))
                .foregroundStyle(OnePagePalette.secondaryText)
                .frame(width: unit.isEmpty ? 0 : 40, alignment: .leading)
            Stepper(title, value: value, in: range, step: step)
                .labelsHidden()
                .controlSize(.mini)
        }
    }

    private func rangeField(_ channel: Int, _ key: WritableKeyPath<LightingAnimation.Channel, Int>) -> some View {
        TextField("Range", value: Binding {
            animation.channels[channel][keyPath: key]
        } set: {
            animation.channels[channel][keyPath: key] = min(max($0, 0), 255)
        }, format: .number)
        .textFieldStyle(.roundedBorder)
        .controlSize(.small)
        .frame(width: 44)
    }
}

// One channel's value over time, with the handles that edit it.
private struct ChannelGraph: View {
    @Binding var animation: LightingAnimation
    let channel: Int
    let span: Double
    @Binding var selectedColor: Int
    let color: Color
    @Binding var frozenSpan: Double?

    private enum Handle: Equatable { case high, low, level, cycle, shift, point(Int) }

    @State private var dragged: Handle?

    var body: some View {
        GeometryReader { geometry in
            let plot = plotRect(geometry.size)
            Canvas { context, _ in draw(context, plot: plot) }
                .contentShape(.rect)
                .gesture(DragGesture(minimumDistance: 0)
                    .onChanged { drag in
                        if dragged == nil {
                            dragged = handle(near: drag.startLocation, plot: plot)
                            if dragged != nil { frozenSpan = span }
                            if case let .point(color)? = dragged { selectedColor = color }
                        }
                        if let dragged { move(dragged, to: drag.location, plot: plot) }
                    }
                    .onEnded { _ in
                        dragged = nil
                        frozenSpan = nil
                    })
        }
        .accessibilityElement()
        .accessibilityLabel("\(LightingEditorSheet.channelNames[channel]) over time")
    }

    private var settings: LightingAnimation.Channel { animation.channels[channel] }

    private func plotRect(_ size: CGSize) -> CGRect {
        let top: CGFloat = animation.usesChannels ? 20 : 8
        return CGRect(x: LightingEditorSheet.plotLeading, y: top,
                      width: size.width - LightingEditorSheet.plotLeading - LightingEditorSheet.plotTrailing,
                      height: size.height - top - 16)
    }

    private func x(_ time: Double, _ plot: CGRect) -> CGFloat { plot.minX + plot.width * CGFloat(time / span) }
    private func y(_ value: Double, _ plot: CGRect) -> CGFloat { plot.maxY - plot.height * CGFloat(value / 255) }
    private func level(at y: CGFloat, _ plot: CGRect) -> Int { min(max(Int((255 * (plot.maxY - y) / plot.height).rounded()), 0), 255) }
    private func time(at x: CGFloat, _ plot: CGRect) -> Double { min(max(Double((x - plot.minX) / plot.width) * span, 0), span) }

    private func handles(_ plot: CGRect) -> [(Handle, CGPoint)] {
        if !animation.usesChannels {
            return animation.palette.indices.map {
                (.point($0), CGPoint(x: x(Double($0), plot), y: y(animation.component($0, channel), plot)))
            }
        }
        if settings.curve == "constant" { return [(.level, CGPoint(x: plot.maxX, y: y(Double(settings.high), plot)))] }
        var result: [(Handle, CGPoint)] = [
            (.high, CGPoint(x: plot.maxX, y: y(Double(settings.high), plot))),
            (.low, CGPoint(x: plot.maxX, y: y(Double(settings.low), plot))),
        ]
        if settings.speed > 0 {
            result.append((.cycle, CGPoint(x: x(min(settings.cycleBreaths, span), plot), y: plot.minY - 12)))
            let peak = animation.peak(channel)
            result.append((.shift, CGPoint(x: x(peak, plot), y: y(animation.value(channel, at: peak), plot))))
        }
        return result
    }

    private func handle(near point: CGPoint, plot: CGRect) -> Handle? {
        handles(plot)
            .map { ($0.0, hypot($0.1.x - point.x, $0.1.y - point.y)) }
            .filter { $0.1 <= 12 }
            .min { $0.1 < $1.1 }?.0
    }

    private func move(_ handle: Handle, to point: CGPoint, plot: CGRect) {
        switch handle {
        case .high: animation.channels[channel].high = level(at: point.y, plot)
        case .low: animation.channels[channel].low = level(at: point.y, plot)
        case .level:
            animation.channels[channel].high = level(at: point.y, plot)
            animation.channels[channel].low = level(at: point.y, plot)
        case .cycle:
            let breaths = max(time(at: point.x, plot), 0.5)
            animation.channels[channel].speed = min(max(Int((128 / breaths).rounded()), 1), 255)
        case .shift:
            let peakPhase = settings.curve == "sawtooth" ? 0.999 : 0.5
            let phase = (peakPhase - time(at: point.x, plot) / settings.cycleBreaths) * 256
            animation.channels[channel].phase = (Int(phase.rounded()) % 256 + 256) % 256
        case let .point(color):
            var rgb = Int(animation.palette[color], radix: 16) ?? 0
            let shift = 16 - 8 * channel
            rgb = rgb & ~(255 << shift) | level(at: point.y, plot) << shift
            animation.palette[color] = String(format: "%06x", rgb)
        }
    }

    private func draw(_ context: GraphicsContext, plot: CGRect) {
        let palette = !animation.usesChannels
        // Grid and axes. The palette marks colors; channels mark breaths.
        let labelStep = span > 8 ? 2 : 1
        for mark in 0...Int(span) {
            var line = Path()
            line.move(to: CGPoint(x: x(Double(mark), plot), y: plot.minY))
            line.addLine(to: CGPoint(x: x(Double(mark), plot), y: plot.maxY))
            context.stroke(line, with: .color(.white.opacity(mark == 0 ? 0.25 : 0.07)), lineWidth: 1)
            let text: String
            if palette {
                text = mark < animation.palette.count ? "\(mark + 1)" : ""
            } else {
                text = mark % labelStep == 0 ? (mark == Int(span) ? "\(mark) breaths" : "\(mark)") : ""
            }
            context.draw(Text(text).font(.system(size: 9)).foregroundColor(.white.opacity(0.5)),
                         at: CGPoint(x: x(Double(mark), plot), y: plot.maxY + 9),
                         anchor: mark == Int(span) ? .trailing : .center)
        }
        for value in [0.0, 255] {
            context.draw(Text("\(Int(value))").font(.system(size: 9)).foregroundColor(.white.opacity(0.5)),
                         at: CGPoint(x: plot.minX - 13, y: y(value, plot)))
        }

        // The curve.
        let samples = 500
        var curve = Path()
        var fill = Path()
        fill.move(to: CGPoint(x: plot.minX, y: plot.maxY))
        for step in 0...samples {
            let time = span * Double(step) / Double(samples)
            let point = CGPoint(x: x(time, plot), y: y(animation.value(channel, at: time), plot))
            if step == 0 { curve.move(to: point) } else { curve.addLine(to: point) }
            fill.addLine(to: point)
        }
        fill.addLine(to: CGPoint(x: plot.maxX, y: plot.maxY))
        fill.closeSubpath()
        context.fill(fill, with: .linearGradient(
            Gradient(colors: [color.opacity(0.35), color.opacity(0.03)]),
            startPoint: CGPoint(x: 0, y: plot.minY), endPoint: CGPoint(x: 0, y: plot.maxY)))
        context.stroke(curve, with: .color(color), lineWidth: 2)

        if palette {
            for (handle, point) in handles(plot) {
                guard case let .point(index) = handle else { continue }
                circle(context, at: point, color: index == selectedColor ? .white : color, large: index == selectedColor)
                if handle == dragged { callout(context, "Color \(index + 1): \(Int(animation.component(index, channel)))", at: point) }
            }
            return
        }
        for (handle, point) in handles(plot) {
            switch handle {
            case .high, .low, .level:
                var line = Path()
                line.move(to: CGPoint(x: plot.minX, y: point.y))
                line.addLine(to: CGPoint(x: plot.maxX, y: point.y))
                context.stroke(line, with: .color(.white.opacity(0.35)), style: StrokeStyle(lineWidth: 1, dash: [3, 3]))
                circle(context, at: point, color: .white)
                let name = handle == .high ? "High" : handle == .low ? "Low" : "Level"
                context.draw(Text(name).font(.system(size: 9)).foregroundColor(.white.opacity(0.6)),
                             at: CGPoint(x: plot.maxX - 12, y: point.y + (handle == .high ? 9 : -9)), anchor: .trailing)
                if handle == dragged {
                    callout(context, "\(name) \(handle == .low ? settings.low : settings.high)", at: point)
                }
            case .cycle:
                var bracket = Path()
                bracket.move(to: CGPoint(x: plot.minX, y: point.y + 4))
                bracket.addLine(to: CGPoint(x: plot.minX, y: point.y))
                bracket.addLine(to: point)
                context.stroke(bracket, with: .color(color.opacity(0.8)), lineWidth: 1.5)
                circle(context, at: point, color: color)
                context.draw(Text("1 cycle").font(.system(size: 9, weight: .semibold)).foregroundColor(color),
                             at: CGPoint(x: point.x + 9, y: point.y), anchor: .leading)
                if handle == dragged {
                    callout(context, String(format: "%g breaths", (settings.cycleBreaths * 10).rounded() / 10), at: point)
                }
            case .shift:
                diamond(context, at: point)
                if handle == dragged {
                    callout(context, "Shift \(Int((Double(settings.phase) * 360 / 256).rounded()))°", at: point)
                }
            case .point:
                break
            }
        }
    }

    private func circle(_ context: GraphicsContext, at point: CGPoint, color: Color, large: Bool = false) {
        let radius: CGFloat = large ? 6 : 5
        let rect = CGRect(x: point.x - radius, y: point.y - radius, width: 2 * radius, height: 2 * radius)
        context.fill(Path(ellipseIn: rect), with: .color(OnePagePalette.chromeColor))
        context.stroke(Path(ellipseIn: rect), with: .color(color), lineWidth: 2)
    }

    private func diamond(_ context: GraphicsContext, at point: CGPoint) {
        var path = Path()
        path.move(to: CGPoint(x: point.x, y: point.y - 6))
        path.addLine(to: CGPoint(x: point.x + 6, y: point.y))
        path.addLine(to: CGPoint(x: point.x, y: point.y + 6))
        path.addLine(to: CGPoint(x: point.x - 6, y: point.y))
        path.closeSubpath()
        context.fill(path, with: .color(color))
        context.stroke(path, with: .color(.white), lineWidth: 1.5)
    }

    // The dragged value in a bubble above the handle, or below it near the top.
    private func callout(_ context: GraphicsContext, _ text: String, at point: CGPoint) {
        let label = context.resolve(Text(text).font(.system(size: 10, weight: .semibold)).foregroundColor(.black))
        let size = label.measure(in: CGSize(width: 200, height: 40))
        let width = size.width + 12
        let left = min(max(point.x - width / 2, 0), context.clipBoundingRect.maxX - width)
        let above = point.y - size.height - 16
        let box = CGRect(x: left, y: above >= 0 ? above : point.y + 10, width: width, height: size.height + 6)
        context.fill(Path(roundedRect: box, cornerRadius: 5), with: .color(.white))
        context.draw(label, at: CGPoint(x: box.midX, y: box.midY))
    }
}

// The rear-centre colour over the animation's time window.
struct LightingColorStrip: View {
    let animation: LightingAnimation
    var span: Double?
    var leading: CGFloat = 0
    var trailing: CGFloat = 0

    var body: some View {
        Canvas { context, size in
            let plot = CGRect(x: leading, y: 0, width: size.width - leading - trailing, height: size.height)
            let span = span ?? animation.span
            let samples = 300
            for step in 0..<samples {
                let time = span * Double(step) / Double(samples)
                let color = Color(red: animation.value(0, at: time) / 255, green: animation.value(1, at: time) / 255,
                                  blue: animation.value(2, at: time) / 255)
                let rect = CGRect(x: plot.minX + plot.width * CGFloat(step) / CGFloat(samples), y: plot.minY,
                                  width: plot.width / CGFloat(samples) + 0.5, height: plot.height)
                context.fill(Path(rect), with: .color(color))
            }
            context.stroke(Path(roundedRect: plot, cornerRadius: 4), with: .color(.white.opacity(0.15)))
        }
        .clipShape(.rect(cornerRadius: 4))
        .accessibilityHidden(true)
    }
}

// Three small channel lines for the Lighting panel.
struct LightingSparkline: View {
    let animation: LightingAnimation

    var body: some View {
        Canvas { context, size in
            let span = animation.span
            for channel in 0..<3 {
                var path = Path()
                for step in 0...120 {
                    let time = span * Double(step) / 120
                    let point = CGPoint(x: size.width * CGFloat(step) / 120,
                                        y: (size.height - 2) * (1 - CGFloat(animation.value(channel, at: time) / 255)) + 1)
                    if step == 0 { path.move(to: point) } else { path.addLine(to: point) }
                }
                context.stroke(path, with: .color(LightingEditorSheet.channelColors[channel]), lineWidth: 1.5)
            }
        }
        .accessibilityHidden(true)
    }
}
