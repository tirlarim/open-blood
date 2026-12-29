import CoreGraphics
import Foundation
import OpenBloodXPCProtocol

struct CoreCommand {
    let method: String
    let params: [String: Any]

    init(_ method: String, _ params: [String: Any] = [:]) {
        self.method = method
        self.params = params
    }
}

@MainActor
final class CoreClient {
    private var connection: NSXPCConnection?
    // Responses by method name that replace the service, for rendering screens without a mouse.
    private let sampleReplies: [String: Any]?

    init(sampleReplies: [String: Any]? = nil) {
        self.sampleReplies = sampleReplies
    }

    // Input Monitoring gates HID access on macOS. Sample replies need no access.
    var inputAccessGranted: Bool { sampleReplies != nil || CGPreflightListenEventAccess() }

    func reconnect() {
        connection?.invalidate()
        connection = nil
    }

    func request<Result: Decodable>(_ command: CoreCommand) async throws -> Result {
        let response = if let sampleReplies {
            try sampleReply(command, from: sampleReplies)
        } else {
            try await send(command)
        }
        let reply = try JSONDecoder().decode(CoreResponse<Result>.self, from: response)
        guard reply.version == 1 else { throw CoreClientError.invalidReply }
        if let failure = reply.error { throw failure }
        guard let result = reply.result else { throw CoreClientError.invalidReply }
        return result
    }

    func execute(_ command: CoreCommand) async throws {
        let _: Acknowledgement = try await request(command)
    }

    private func sampleReply(_ command: CoreCommand, from replies: [String: Any]) throws -> Data {
        guard let reply = replies[command.method] else {
            throw ServiceError(code: "unknown-method", message: "No sample reply for \(command.method).")
        }
        return try JSONSerialization.data(withJSONObject: reply)
    }

    private func send(_ command: CoreCommand) async throws -> Data {
        let payload = try JSONSerialization.data(withJSONObject: [
            "version": 1, "method": command.method, "params": command.params
        ])
        let connection = activeConnection()
        do {
            return try await withCheckedThrowingContinuation { continuation in
                let remote = connection.remoteObjectProxyWithErrorHandler { @Sendable error in
                    continuation.resume(throwing: error)
                }
                guard let proxy = remote as? OpenBloodXPC else {
                    continuation.resume(throwing: CoreClientError.invalidReply)
                    return
                }
                proxy.sendRequest(payload) { @Sendable data in continuation.resume(returning: data) }
            }
        } catch {
            if self.connection === connection { reconnect() }
            throw error
        }
    }

    private func activeConnection() -> NSXPCConnection {
        if let connection { return connection }
        let connection = NSXPCConnection(serviceName: "com.tirlarim.openblood.core")
        connection.remoteObjectInterface = NSXPCInterface(with: OpenBloodXPC.self)
        connection.resume()
        self.connection = connection
        return connection
    }

    private struct Acknowledgement: Decodable {}

    private struct CoreResponse<Result: Decodable>: Decodable {
        let version: Int
        let result: Result?
        let error: ServiceError?
    }

    struct ServiceError: Decodable, LocalizedError {
        let code: String
        let message: String
        var errorDescription: String? { message }
    }
}

enum CoreClientError: LocalizedError {
    case invalidReply
    case disconnected
    case unsupportedFirmware
    case busy

    var errorDescription: String? {
        switch self {
        case .invalidReply: "OpenBlood Core returned an invalid reply."
        case .disconnected: "The mouse connection changed. Refresh its settings and try again."
        case .unsupportedFirmware: "This firmware does not have a verified settings layout."
        case .busy: "Wait for the current mouse operation to finish, then try again."
        }
    }
}

struct CoreRepair: Decodable {
    let changed: Bool
}

struct CoreScan: Decodable {
    let devices: [CoreDevice]
    let inputMonitoringGranted: Bool
}

struct CoreDevice: Decodable {
    enum State: String, Decodable { case ready, detected, bootloader }

    let vendorId: Int
    let productId: Int
    let connectionId: String?
    let state: State
    let identity: Identity?
    let detail: String

    var usbID: String { String(format: "%04X:%04X", vendorId, productId) }

    struct Identity: Decodable {
        let modelId: String
        let modelName: String
        let mode: ProgrammingMode?
        let firmwareVersion: Int

        var displayVersion: String { String(format: "V%03X", firmwareVersion) }
    }
}

struct CoreLimits: Decodable {
    struct Range: Decodable {
        let min: Int
        let max: Int
        let step: Int?

        var values: [Int] { Array(min...max) }
    }

    struct Effect: Decodable, Identifiable, Hashable {
        let id: String
        let label: String
    }

    let cpi: Range
    let buttonDelayMs: Range
    let calibrationLevel: Range
    let brightness: Range
    struct LightingPreset: Decodable, Identifiable {
        let id: String
        let label: String
        let animation: LightingAnimation
    }

    let reportingRates: [Int]
    let lightingEffects: [Effect]
    // Present from the service version with smooth-palette animations.
    let lightingCurves: [String]?
    let lightingSpeed: Range?
    let lightingPresets: [LightingPreset]?
}

struct CoreInfo: Decodable { let limits: CoreLimits }

struct CoreFirmwareCatalog: Decodable { let images: [RecoveryFirmware] }

struct CoreButtonCatalog: Decodable {
    struct Action: Decodable {
        let name: String
        let label: String
        let menu: String?
    }

    let office: [Action]
    let media: [Action]
}

struct CoreBootloader: Decodable { let modelId: String? }

struct CoreCpi: Decodable {
    enum Source: String, Decodable { case custom, factory, unknown }

    struct Table: Decodable {
        let startupPreset: Int
        let presets: [CpiPreset]
    }

    let source: Source
    let activePreset: Int?
    let factory: Table
    let custom: Table?
    // The highest CPI this mouse's sensor takes.
    let maxCpi: Int?

    var selectedTable: Table? {
        switch source {
        case .custom: custom
        case .factory: factory
        case .unknown: nil
        }
    }
}

struct CoreReportingRate: Decodable {
    let activeHz: Int?
    let savedHz: Int?
    // The highest rate this mouse offers.
    let maxHz: Int?
}

struct CoreButtonDelay: Decodable {
    let milliseconds: Int
    let custom: Bool
}

struct CoreCalibrationMeasurement: Decodable { let level: Int }

struct CoreCalibration: Decodable {
    struct Level: Decodable {
        let level: Int
        let manual: Bool
    }
    let active: Level
    let saved: Level?
}

struct CoreLighting: Decodable {
    let activeBrightness: Int
    let savedBrightness: Int?
    let savedEffect: String?
    let savedWave: String?
    let savedSpeed: Int?
    let savedPalette: [String]?
    let savedChannels: [LightingAnimation.Channel]?
    let smoothPalettePatch: Bool?
    // Present from the service version with wheel colors.
    let wheelColorPatch: Bool?
    let wheelColors: [String]?
}

struct CoreButtons: Decodable {
    struct Input: Decodable {
        struct Shortcut: Decodable {
            let usage: UInt8
            let modifiers: [String]
        }

        let label: String
        let keyboardUsage: UInt8?
        let keyboardShortcut: Shortcut?
        let cpiAction: String?
    }

    let preset: Int
    let custom: Bool
    let inputs: [String: Input]
}

struct CoreButtonPresets: Decodable {
    let enabledCount: Int
}

struct CoreButtonTrigger: Decodable { let input: String? }

struct CoreClickSettings: Decodable {
    struct Custom: Decodable {
        let assignments: [String: ClickAction]
        let enabled: Bool
        let swapped: Bool
    }
    let factory: [String: ClickAction]
    let custom: Custom?
}
