import AppKit
import Foundation
import SwiftUI

// A smooth-palette lighting animation, as lighting.setAnimation takes it.
struct LightingAnimation: Codable, Equatable {
    struct Channel: Codable, Equatable {
        // Added to a 16-bit phase per breathing step: one cycle takes 128 / speed breaths, and 0 holds still.
        var speed: Int
        var curve: String
        var phase: Int
        var low: Int
        var high: Int

        var moves: Bool { speed > 0 && curve != "constant" }
        var cycleBreaths: Double { 128 / Double(max(speed, 1)) }
    }

    var wave: String
    // The firmware's speed setting: 0 is the stock speed, 2, between settings 1 and 2.
    var speed: Int
    var palette: [String]
    var channels: [Channel]

    static let channelWave = "channels"
    static let fade = "fade"
    // Firmware speed settings from slowest to fastest, with their breathing increments 1, 2, 3, 4, 6, 8, 11, and 15.
    static let speedOrder = [1, 0, 2, 3, 4, 5, 6, 7]

    var usesChannels: Bool { wave == Self.channelWave }

    var params: [String: Any] {
        [
            "wave": wave,
            "speed": speed,
            "palette": palette,
            "channels": channels.map {
                ["speed": $0.speed, "curve": $0.curve, "phase": $0.phase, "low": $0.low, "high": $0.high] as [String: Any]
            }
        ]
    }

    // The saved animation. Channel mode stores its settings over the palette, and a palette animation has no
    // channels, so the missing half comes from the first preset that has it.
    init?(_ lighting: CoreLighting, presets: [CoreLimits.LightingPreset]) {
        guard lighting.smoothPalettePatch == true, let wave = lighting.savedWave else { return nil }
        let channelPreset = presets.first { $0.animation.usesChannels }?.animation
        let palette = wave == Self.channelWave ? presets.first { !$0.animation.usesChannels }?.animation.palette : lighting.savedPalette
        let channels = lighting.savedChannels ?? channelPreset?.channels
        guard let palette, let channels, palette.count == 7, channels.count == 3 else { return nil }
        self.init(wave: wave, speed: lighting.savedSpeed ?? 0, palette: palette, channels: channels)
    }

    init(wave: String, speed: Int, palette: [String], channels: [Channel]) {
        self.wave = wave
        self.speed = speed
        self.palette = palette
        self.channels = channels
    }

    // Whether two animations look the same on the mouse.
    func shows(_ other: LightingAnimation) -> Bool {
        guard wave == other.wave, speed == other.speed else { return false }
        return usesChannels ? channels == other.channels : palette == other.palette
    }

    // MARK: Values over time, in breaths at the selected speed

    // The graph's time window: the palette's seven breaths, or whole breaths that show one cycle of the slowest
    // moving channel, 4 to 16 of them.
    var span: Double {
        if !usesChannels { return Double(palette.count) }
        let longest = channels.filter(\.moves).map(\.cycleBreaths).max() ?? 4
        return min(16, max(4, longest.rounded(.up)))
    }

    static func shape(_ curve: String, _ phase: Double) -> Double {
        let p = phase - phase.rounded(.down)
        let triangle = 1 - abs(2 * p - 1)
        switch curve {
        case "triangle": return triangle
        case "sine": return (1 - cos(2 * .pi * p)) / 2
        case "log": return Foundation.log(1 + 63 * triangle) / Foundation.log(64)
        case "steps": return min(3, (4 * triangle).rounded(.down)) / 3
        case "sawtooth": return p
        default: return 1
        }
    }

    func component(_ color: Int, _ channel: Int) -> Double {
        Double((Int(palette[color], radix: 16) ?? 0) >> (16 - 8 * channel) & 255)
    }

    // A channel's value 0-255 at a time in breaths.
    func value(_ channel: Int, at time: Double) -> Double {
        if !usesChannels {
            let color = Int(time.rounded(.down)) % palette.count
            let t = time - time.rounded(.down)
            let current = component(color, channel)
            if wave == Self.fade {
                return current + (component((color + 1) % palette.count, channel) - current) * t
            }
            return current * Self.shape(wave, t)
        }
        let settings = channels[channel]
        if !settings.moves && settings.curve == "constant" { return Double(settings.high) }
        let phase = time * Double(settings.speed) / 128 + Double(settings.phase) / 256
        return Double(settings.low) + Double(settings.high - settings.low) * Self.shape(settings.curve, phase)
    }

    // The first peak of a channel, where its shift handle sits.
    func peak(_ channel: Int) -> Double {
        let settings = channels[channel]
        guard settings.speed > 0 else { return 0 }
        let peakPhase = settings.curve == "sawtooth" ? 0.999 : 0.5
        var time = (peakPhase - Double(settings.phase) / 256) * settings.cycleBreaths
        while time < 0 { time += settings.cycleBreaths }
        return time
    }
}

extension Color {
    init(hex: String) {
        self.init(rgb: UInt32(hex, radix: 16) ?? 0)
    }

    var hex: String {
        let color = NSColor(self).usingColorSpace(.sRGB) ?? .black
        let value = [color.redComponent, color.greenComponent, color.blueComponent]
            .map { min(max(Int(($0 * 255).rounded()), 0), 255) }
        return String(format: "%02x%02x%02x", value[0], value[1], value[2])
    }
}
