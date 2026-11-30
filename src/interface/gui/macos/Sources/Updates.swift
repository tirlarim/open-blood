import Combine
import Sparkle
import SwiftUI

/// Checks for new releases with Sparkle. The feed and its public key are in Info.plist; Sparkle
/// asks on the second launch whether to check automatically, then checks once a day.
@MainActor
final class UpdateChecker: ObservableObject {
    private let controller = SPUStandardUpdaterController(
        startingUpdater: true, updaterDelegate: nil, userDriverDelegate: nil)
    @Published private(set) var canCheckForUpdates = false

    init() {
        controller.updater.publisher(for: \.canCheckForUpdates)
            .receive(on: DispatchQueue.main)
            .assign(to: &$canCheckForUpdates)
    }

    func checkForUpdates() {
        controller.checkForUpdates(nil)
    }
}

struct UpdateCommands: Commands {
    @ObservedObject var updates: UpdateChecker

    var body: some Commands {
        CommandGroup(after: .appInfo) {
            Button("Check for Updates…") { updates.checkForUpdates() }
                .disabled(!updates.canCheckForUpdates)
        }
    }
}
