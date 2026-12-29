import AppKit
import CoreGraphics
import SwiftUI

extension Color {
    init(rgb: UInt32) {
        self.init(
            red: Double((rgb >> 16) & 255) / 255,
            green: Double((rgb >> 8) & 255) / 255,
            blue: Double(rgb & 255) / 255
        )
    }
}

@main
enum OpenBloodMain {
    static func main() {
        let arguments = CommandLine.arguments
        if let index = arguments.firstIndex(of: "--render") {
            ScreenRenderer.run(Array(arguments[(index + 1)...]))
        } else {
            OpenBloodApp.main()
        }
    }
}

struct OpenBloodApp: App {
    @NSApplicationDelegateAdaptor private var delegate: OpenBloodAppDelegate

    var body: some Scene {
        Window("OpenBlood", id: "device") {
            DeviceWindow(controller: delegate.controller)
        }
        .defaultSize(width: OnePageLayout.wideLayoutMinimumWidth, height: 600)
        .windowResizability(.contentMinSize)
        .commands {
            DeviceCommands()
            UpdateCommands(updates: delegate.updates)
        }

        Window("About OpenBlood", id: "about") {
            AboutView()
        }
        .windowStyle(.hiddenTitleBar)
        .windowResizability(.contentSize)
        .commandsRemoved()
    }
}

@MainActor
private final class OpenBloodAppDelegate: NSObject, NSApplicationDelegate {
    let controller = DeviceController()
    let updates = UpdateChecker()
    private var waitingToTerminate = false

    func applicationDidFinishLaunching(_ notification: Notification) {
        NSApp.activate()
    }

    func applicationShouldTerminateAfterLastWindowClosed(_ sender: NSApplication) -> Bool { true }

    func applicationShouldTerminate(_ sender: NSApplication) -> NSApplication.TerminateReply {
        if waitingToTerminate { return .terminateLater }
        guard controller.isWriting else { return .terminateNow }

        waitingToTerminate = true
        Task {
            await controller.waitForWrite()
            sender.reply(toApplicationShouldTerminate: true)
        }
        return .terminateLater
    }
}

private struct DeviceCommands: Commands {
    @Environment(\.openWindow) private var openWindow
    @FocusedValue(DeviceController.self) private var controller

    var body: some Commands {
        CommandGroup(replacing: .appInfo) {
            Button("About OpenBlood") { openWindow(id: "about") }
        }

        CommandGroup(after: .saveItem) {
            Button("Apply Changes") {
                Task { await controller?.apply() }
            }
            .keyboardShortcut("s", modifiers: .command)
            .disabled(controller?.canApply != true)

            Button("Refresh") {
                Task { await controller?.refresh() }
            }
            .keyboardShortcut("r", modifiers: .command)
            .disabled(controller?.canRefresh != true)
        }
    }
}

@MainActor
@Observable
final class DeviceController {
    enum Screen {
        case loading
        case permission
        case disconnected
        case multipleDevices
        case detected(CoreDevice)
        case connected(CoreDevice, CoreDevice.Identity, ProgrammingMode, DeviceSettings, [RecoveryFirmware])
        case recovery(CoreDevice, RecoveryTarget)
        case unknownBootloader(CoreDevice)
        case error(String)
    }

    private enum Operation { case refresh, inspectPreset, apply, install, calibrate }

    private let client: CoreClient
    private var operation: Operation?
    private var isRepairing = false
    // The errors of the running operation. An open alert keeps its text, so they are shown together at the end.
    private var failures: [String] = []
    private var writeCompletion: CheckedContinuation<Void, Never>?
    private var presetAfterApply: Int?
    var screen = Screen.loading
    var errorMessage: String?

    init(client: CoreClient = CoreClient()) {
        self.client = client
    }

    private var hasEdits: Bool {
        if case let .connected(_, _, _, settings, _) = screen { return settings.hasChanges }
        return false
    }

    var isBusy: Bool { operation != nil }
    var isWriting: Bool { operation == .apply || operation == .install || isRepairing }
    // The calibration sheet stays usable, so measuring does not block the window.
    var blocksWindow: Bool { isBusy && operation != .apply && operation != .calibrate }
    var canApply: Bool { !isBusy && hasEdits }
    var canRefresh: Bool { !isBusy && !hasEdits }

    func waitForWrite() async {
        guard isWriting else { return }
        await withCheckedContinuation { writeCompletion = $0 }
    }

    func refresh() async {
        guard canRefresh else { return }
        operation = .refresh
        defer { finishWrite() }
        guard client.inputAccessGranted else {
            screen = .permission
            return
        }
        client.reconnect()
        await refreshScreen()
    }

    func inspectPreset(_ preset: Int, device: CoreDevice, settings: DeviceSettings) async {
        guard !blocksWindow else { return }
        if operation == .apply {
            presetAfterApply = settings.buttonTables[preset] == nil ? preset : nil
        }
        guard preset != settings.draft.buttonPreset else { return }
        if settings.buttonTables[preset] != nil {
            settings.draft.buttonPreset = preset
            return
        }
        guard !isBusy else { return }
        operation = .inspectPreset
        defer { operation = nil }
        do {
            try await verifyConnection(device)
            let table: CoreButtons = try await client.request(.init("buttons.get", ["preset": preset]))
            settings.buttonTables[preset] = table
            settings.draft.buttonPreset = preset
        } catch {
            errorMessage = error.localizedDescription
        }
    }

    func apply() async {
        guard !isBusy, case let .connected(device, _, mode, settings, _) = screen else { return }
        let commands = settings.edits
        guard !commands.isEmpty else { return }
        operation = .apply
        settings.beginApply()
        let writes = commands.map { ["method": $0.method, "params": $0.params] as [String: Any] }
        do {
            try await send(.init("device.apply", ["commands": writes]), to: device)
        } catch let error as CoreClient.ServiceError where error.code == "device-busy" {
            errorMessage = error.localizedDescription
            settings.finishApply(readback: nil)
            presetAfterApply = nil
            finishWrite()
            return
        } catch {
            report(error.localizedDescription)
        }

        var presetToInspect: Int?
        do {
            let readback = try await readScreen(openConnection: device.connectionId)
            if case let .connected(current, identity, currentMode, confirmedSettings, images) = readback,
               let connectionId = device.connectionId, current.connectionId == connectionId, currentMode == mode {
                presetToInspect = presetAfterApply ?? settings.presetSelectedDuringApply
                settings.finishApply(readback: confirmedSettings)
                screen = .connected(current, identity, currentMode, settings, images)
            } else {
                settings.finishApply(readback: nil)
                screen = readback
            }
        } catch {
            settings.finishApply(readback: nil)
            report(error.localizedDescription)
        }
        presetAfterApply = nil
        finishWrite()

        if let presetToInspect,
           case let .connected(current, _, _, settings, _) = screen,
           (1...max(1, settings.enabledButtonPresets)).contains(presetToInspect) {
            await inspectPreset(presetToInspect, device: current, settings: settings)
        }
    }

    // Automatic sensor calibration: start when the user begins the movement and finish when
    // it ends. The measured level is not saved.
    func startCalibration() async throws {
        guard !isBusy, case .connected = screen else { throw CoreClientError.busy }
        operation = .calibrate
        do {
            try await client.execute(.init("calibration.measureStart"))
        } catch {
            if operation == .calibrate { operation = nil }
            throw error
        }
    }

    func finishCalibration() async throws -> Int {
        guard operation == .calibrate else { throw CoreClientError.busy }
        defer { if operation == .calibrate { operation = nil } }
        let measurement: CoreCalibrationMeasurement = try await client.request(.init("calibration.measureFinish"))
        return measurement.level
    }

    func cancelCalibration() async {
        guard operation == .calibrate else { return }
        operation = nil
        try? await client.execute(.init("calibration.measureCancel"))
    }

    func revert() {
        guard case let .connected(_, _, _, settings, _) = screen else { return }
        presetAfterApply = nil
        settings.revert()
    }

    func install(_ image: RecoveryFirmware, on device: CoreDevice, recover: Bool, animations: Bool = false) async {
        guard !isBusy else { return }
        operation = .install
        defer { finishWrite() }
        do {
            var params: [String: Any] = ["modelId": image.modelId, "mode": image.mode.rawValue, "version": image.version]
            if animations, let patch = image.animationPatch { params["patch"] = patch }
            try await send(.init(recover ? "firmware.recover" : "firmware.switch", params), to: device)
        } catch {
            report(error.localizedDescription)
        }
        await refreshScreen()
    }

    private func report(_ failure: String) {
        if !failures.contains(failure) { failures.append(failure) }
    }

    private func finishWrite() {
        operation = nil
        if !failures.isEmpty {
            errorMessage = failures.joined(separator: "\n\n")
            failures = []
        }
        let completion = writeCompletion
        writeCompletion = nil
        completion?.resume()
    }

    private func send(_ command: CoreCommand, to device: CoreDevice) async throws {
        guard let connectionId = device.connectionId else { throw CoreClientError.disconnected }
        var params = command.params
        params["connectionId"] = connectionId
        try await client.execute(.init(command.method, params))
    }

    private func verifyConnection(_ device: CoreDevice) async throws {
        let scan: CoreScan = try await client.request(.init("devices.scan"))
        guard let connectionId = device.connectionId, scan.devices.count == 1,
              scan.devices.first?.connectionId == connectionId, scan.devices.first?.state == device.state else {
            throw CoreClientError.disconnected
        }
    }

    private func refreshScreen() async {
        do {
            screen = try await readScreen()
        } catch {
            screen = .error(error.localizedDescription)
        }
    }

    // WorkShop saves click presets and a Triple Fire that stop all key presses. The service replaces
    // them and restarts the mouse, which gives it a new connection.
    private func repairButtons() async throws -> Bool {
        isRepairing = true
        defer { isRepairing = false }
        let repair: CoreRepair = try await client.request(.init("buttons.repair"))
        return repair.changed
    }

    // The connection that is already open is not repaired: a restart would drop the edits made meanwhile.
    private func readScreen(repairs: Bool = true, openConnection: String? = nil) async throws -> Screen {
        let scan: CoreScan = try await client.request(.init("devices.scan"))
        guard let device = scan.devices.first else { return .disconnected }
        guard scan.devices.count == 1 else { return .multipleDevices }
        switch device.state {
        case .detected:
            return scan.inputMonitoringGranted ? .detected(device) : .permission
        case .bootloader:
            let bootloader: CoreBootloader = try await client.request(.init("bootloader.identify"))
            guard let modelId = bootloader.modelId else { return .unknownBootloader(device) }
            let images = try await firmwareImages(for: modelId)
            guard let first = images.first else { return .unknownBootloader(device) }
            return .recovery(device, .init(model: first.modelName, defaultImage: first, additionalImages: Array(images.dropFirst())))
        case .ready:
            guard let identity = device.identity, let mode = identity.mode else {
                throw CoreClientError.unsupportedFirmware
            }
            if repairs, openConnection == nil || device.connectionId != openConnection {
                do {
                    if try await repairButtons() { return try await readScreen(repairs: false) }
                } catch let failure as CoreClient.ServiceError where failure.code != "device-busy" {
                    // The mouse may have left. Without a screen to show, the first failure is the reason.
                    guard let screen = try? await readScreen(repairs: false) else { throw failure }
                    report(failure.message)
                    return screen
                }
            }
            let settings = try await readSettings(for: mode)
            return .connected(device, identity, mode, settings, try await firmwareImages(for: identity.modelId))
        }
    }

    private func firmwareImages(for modelId: String) async throws -> [RecoveryFirmware] {
        let catalog: CoreFirmwareCatalog = try await client.request(.init("firmware.catalog"))
        return catalog.images.filter { $0.modelId == modelId }.sorted {
            if $0.mode != $1.mode { return $0.mode == .fullKey }
            return $0.version > $1.version
        }
    }

    // The service limits cover every sensor. The mouse's own sensor can stop lower.
    private func cpiLimits(_ limits: CoreLimits.Range, mouse cpi: CoreCpi) -> CoreLimits.Range {
        CoreLimits.Range(min: limits.min, max: min(limits.max, cpi.maxCpi ?? limits.max), step: limits.step)
    }

    private func readSettings(for mode: ProgrammingMode) async throws -> DeviceSettings {
        let info: CoreInfo = try await client.request(.init("service.info"))
        let cpi: CoreCpi = try await client.request(.init("cpi.get"))
        let rate: CoreReportingRate = try await client.request(.init("reportingRate.get"))
        let delay: CoreButtonDelay = try await client.request(.init("buttonDelay.get"))
        let calibration: CoreCalibration = try await client.request(.init("calibration.get"))
        let lighting: CoreLighting = try await client.request(.init("lighting.get"))
        let buttons: CoreButtons = try await client.request(.init("buttons.get"))
        let buttonCatalog: CoreButtonCatalog = try await client.request(.init("buttons.catalog"))
        // Left Click Programming has one button table, and 1, N, and 3 select the click mode.
        var presets: CoreButtonPresets?
        var trigger: CoreButtonTrigger?
        var clicks: CoreClickSettings?
        if mode == .leftClick {
            clicks = try await client.request(.init("click.get"))
        } else {
            presets = try await client.request(.init("buttons.presets"))
            trigger = try await client.request(.init("buttons.trigger"))
        }
        return DeviceSettings(
            limits: info.limits, resolution: ResolutionSettings(cpi, limits: cpiLimits(info.limits.cpi, mouse: cpi)),
            buttons: buttons, buttonPresets: presets, trigger: trigger,
            rate: rate, delay: delay, calibration: calibration, lighting: lighting, clicks: clicks,
            buttonCatalog: buttonCatalog
        )
    }
}

struct DeviceWindow: View {
    let controller: DeviceController

    var body: some View {
        content
            .disabled(controller.blocksWindow)
            .frame(minWidth: 620, minHeight: 420)
            .background(OnePagePalette.canvas)
            .foregroundStyle(OnePagePalette.text)
            .tint(OnePagePalette.accent)
            .preferredColorScheme(.dark)
            .focusedSceneValue(controller)
            .task { await controller.refresh() }
            .onReceive(NotificationCenter.default.publisher(for: NSApplication.didBecomeActiveNotification)) { _ in
                if case .permission = controller.screen, CGPreflightListenEventAccess() {
                    Task { await controller.refresh() }
                }
            }
            .alert("OpenBlood", isPresented: Binding {
                controller.errorMessage != nil
            } set: { presented in
                if !presented { controller.errorMessage = nil }
            }) {
                Button("OK") { controller.errorMessage = nil }
            } message: {
                Text(controller.errorMessage ?? "")
            }
    }

    @ViewBuilder
    private var content: some View {
        switch controller.screen {
        case .loading:
            ProgressView("Reading mouse settings…").frame(maxWidth: .infinity, maxHeight: .infinity)
        case .permission:
            StatusPanel(title: "Input Monitoring", icon: "lock.shield", isBusy: controller.isBusy) {
                Text("Allow OpenBlood to open the mouse’s HID interface in System Settings → Privacy & Security → Input Monitoring.")
                    .foregroundStyle(OnePagePalette.secondaryText)
                Button("Allow Access") {
                    if CGRequestListenEventAccess() {
                        Task { await controller.refresh() }
                    } else {
                        // Opens Privacy & Security → Input Monitoring rather than the Settings home page.
                        NSWorkspace.shared.open(URL(string: "x-apple.systempreferences:com.apple.preference.security?Privacy_ListenEvent")!)
                    }
                }
                .buttonStyle(.borderedProminent)
            }
        case .disconnected:
            status("No mouse connected", "computermouse", "Connect a supported Bloody mouse, then press ⌘R.")
        case .multipleDevices:
            status("Multiple mice detected", "computermouse", "Connect one supported mouse at a time.")
        case let .detected(device):
            status("Mouse detected", "computermouse", device.detail)
        case let .connected(device, identity, mode, settings, images):
            OnePageLayout(
                settings: settings, identity: identity, mode: mode, availableFirmware: images,
                isBusy: controller.isBusy,
                onSwitchFirmware: { image, animations in
                    Task { await controller.install(image, on: device, recover: false, animations: animations) }
                },
                onInspectPreset: { preset in Task { await controller.inspectPreset(preset, device: device, settings: settings) } },
                onRevert: controller.revert,
                onApply: { Task { await controller.apply() } },
                calibration: CalibrationActions(
                    start: { try await controller.startCalibration() },
                    finish: { try await controller.finishCalibration() },
                    cancel: { await controller.cancelCalibration() }
                )
            )
            .id(device.connectionId)
        case let .recovery(device, target):
            StatusPanel(title: "Mouse in bootloader mode", icon: "cpu", isBusy: controller.isBusy) {
                CatalogFirmwareRecovery(target: target) { image in
                    Task { await controller.install(image, on: device, recover: true) }
                }
            }
        case let .unknownBootloader(device):
            status("Mouse model not identified", "cpu", "Bootloader USB ID \(device.usbID) · No verified firmware match. Bloody WorkShop can restore the mouse.")
        case let .error(message):
            status("Unable to read mouse settings", "exclamationmark.triangle", message)
        }
    }

    private func status(_ title: String, _ icon: String, _ message: String) -> some View {
        StatusPanel(title: title, icon: icon, isBusy: controller.isBusy) {
            Text(message).foregroundStyle(OnePagePalette.secondaryText)
        }
    }
}

private struct StatusPanel<Content: View>: View {
    let title: String
    let icon: String
    let isBusy: Bool
    @ViewBuilder let content: () -> Content

    var body: some View {
        VStack(spacing: 12) {
            Image(systemName: icon)
                .font(.system(size: 25, weight: .medium))
                .foregroundStyle(OnePagePalette.accent)
                .frame(width: 56, height: 56)
                .background(OnePagePalette.chromeColor, in: .rect(cornerRadius: 14))
                .accessibilityHidden(true)
            Text(title)
                .font(.system(size: 22, weight: .semibold))
                .accessibilityAddTraits(.isHeader)
            content()
            if isBusy {
                ProgressView().controlSize(.small)
                    .accessibilityLabel("Working with the mouse")
            }
        }
        .font(.system(size: 13))
        .multilineTextAlignment(.center)
        .padding(28)
        .frame(maxWidth: 460)
        .modifier(PanelBackground(fill: OnePagePalette.panel, stroke: OnePagePalette.border))
        .padding(.horizontal, 24)
        .frame(maxWidth: .infinity, maxHeight: .infinity)
    }
}
