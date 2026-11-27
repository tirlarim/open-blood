import AppKit
import SwiftUI

struct AboutView: View {
    static let size = CGSize(width: 416, height: 206)

    private let email = "openblood20k@gmail.com"

    private var build: String {
        let number = Bundle.main.object(forInfoDictionaryKey: "CFBundleVersion") as? String ?? "0"
        return number == "0" ? "—" : number
    }

    private var version: String {
        Bundle.main.object(forInfoDictionaryKey: "CFBundleShortVersionString") as? String ?? "—"
    }

    private var buildDate: Date? {
        guard let url = Bundle.main.url(forResource: "BuildDate", withExtension: "txt"),
              let timestamp = try? String(contentsOf: url, encoding: .utf8) else { return nil }
        return try? Date.ISO8601FormatStyle().parse(timestamp)
    }

    var body: some View {
        HStack(spacing: 23) {
            application

            Rectangle()
                .fill(OnePagePalette.border)
                .frame(width: 1, height: 112)
                .accessibilityHidden(true)

            project
        }
        .foregroundStyle(OnePagePalette.text)
        .frame(width: Self.size.width, height: Self.size.height)
        .background {
            LinearGradient(
                colors: [OnePagePalette.panel, OnePagePalette.chromeColor],
                startPoint: .top,
                endPoint: .bottom
            )
        }
        .preferredColorScheme(.dark)
    }

    private var application: some View {
        VStack(spacing: 8) {
            Image(nsImage: NSWorkspace.shared.icon(forFile: Bundle.main.bundlePath))
                .resizable()
                .interpolation(.high)
                .frame(width: 64, height: 64)
                .accessibilityHidden(true)

            VStack(spacing: 4) {
                Text("OpenBlood")
                    .font(.system(size: 22, weight: .semibold))
                    .foregroundStyle(OnePagePalette.text)
                    .accessibilityAddTraits(.isHeader)

                Text("Version \(version) · Build \(build)")
                    .monospacedDigit()
                if let buildDate {
                    let date = buildDate.formatted(.dateTime.day().month(.abbreviated).year().locale(Locale(identifier: "en_GB")))
                    Text("Built \(date)")
                }
            }
            .font(.system(size: 11))
            .foregroundStyle(OnePagePalette.secondaryText)
        }
        .multilineTextAlignment(.center)
        .frame(width: 139)
    }

    private var project: some View {
        VStack(alignment: .leading, spacing: 12) {
            VStack(alignment: .leading, spacing: 5) {
                Text("Tirlarim")
                    .font(.system(size: 15, weight: .semibold))
                externalLink("GitHub", destination: URL(string: "https://github.com/tirlarim/open-blood")!)
                externalLink(email, destination: URL(string: "mailto:\(email)")!)
            }

            VStack(alignment: .leading, spacing: 4) {
                Text("PolyForm Noncommercial 1.0.0")
                Text("© 2026 Tirlarim")
            }
            .font(.system(size: 11))
            .foregroundStyle(OnePagePalette.secondaryText)
        }
    }

    @ViewBuilder
    private func externalLink(_ title: String, destination: URL) -> some View {
        let link = Link(destination: destination) {
            HStack(spacing: 4) {
                Text(title)
                Image(systemName: "arrow.up.right")
                    .font(.system(size: 8, weight: .semibold))
                    .foregroundStyle(OnePagePalette.accent)
                    .accessibilityHidden(true)
            }
            .font(.system(size: 12))
        }
        .foregroundStyle(OnePagePalette.text)

        if #available(macOS 15.0, *) {
            link.pointerStyle(.link)
        } else {
            link.background { LinkCursorArea().allowsHitTesting(false) }
        }
    }
}

private struct LinkCursorArea: NSViewRepresentable {
    func makeNSView(context: Context) -> CursorView { CursorView() }
    func updateNSView(_ nsView: CursorView, context: Context) {}

    final class CursorView: NSView {
        override func resetCursorRects() {
            super.resetCursorRects()
            addCursorRect(visibleRect, cursor: .pointingHand)
        }
    }
}
