import AppKit
import Foundation

final class FM1MenuBar: NSObject, NSApplicationDelegate {
    private var item: NSStatusItem!
    private var timer: Timer?
    private let repo = NSString(string: "~/Documents/fm1-flasher-extender/cardputer-fm1-flasher-extended").expandingTildeInPath

    func applicationDidFinishLaunching(_ notification: Notification) {
        NSApp.setActivationPolicy(.accessory)
        item = NSStatusBar.system.statusItem(withLength: NSStatusItem.variableLength)
        let menu = NSMenu()
        let state = NSMenuItem(title: "Checking…", action: nil, keyEquivalent: "")
        state.tag = 1
        menu.addItem(state)
        menu.addItem(.separator())
        let start = NSMenuItem(title: "Start watcher", action: #selector(startWatcher), keyEquivalent: "")
        start.target = self
        menu.addItem(start)
        let stop = NSMenuItem(title: "Stop watcher", action: #selector(stopWatcher), keyEquivalent: "")
        stop.target = self
        menu.addItem(stop)
        let refresh = NSMenuItem(title: "Refresh status", action: #selector(refreshStatus), keyEquivalent: "")
        refresh.target = self
        menu.addItem(refresh)
        menu.addItem(.separator())
        let quit = NSMenuItem(title: "Quit menu-bar indicator", action: #selector(quitApp), keyEquivalent: "")
        quit.target = self
        menu.addItem(quit)
        item.menu = menu
        refreshStatus()
        timer = Timer.scheduledTimer(timeInterval: 4, target: self, selector: #selector(refreshStatus), userInfo: nil, repeats: true)
    }

    private func run(_ executable: String, _ args: [String]) -> (Int32, String) {
        let process = Process()
        process.executableURL = URL(fileURLWithPath: executable)
        process.arguments = args
        let pipe = Pipe()
        process.standardOutput = pipe
        process.standardError = pipe
        do {
            try process.run()
            let data = pipe.fileHandleForReading.readDataToEndOfFile()
            process.waitUntilExit()
            return (process.terminationStatus, String(data: data, encoding: .utf8) ?? "")
        } catch {
            return (-1, error.localizedDescription)
        }
    }

    @objc private func refreshStatus() {
        let script = repo + "/scripts/ai-context-watcher.py"
        let result = run("/usr/bin/env", ["python3", script, "status"])
        let running = result.0 == 0 && result.1.contains("watcher running (PID")
        item.button?.title = running ? "🟢 FM-1" : "🔴 FM-1"
        item.menu?.item(withTag: 1)?.title = running ? "FM-1 watcher: Running" : "FM-1 watcher: Stopped"
        item.menu?.item(withTitle: "Start watcher")?.isEnabled = !running
        item.menu?.item(withTitle: "Stop watcher")?.isEnabled = running
    }

    @objc private func startWatcher() {
        _ = run("/bin/bash", [repo + "/scripts/start-ai-context.sh"])
        refreshStatus()
    }

    @objc private func stopWatcher() {
        _ = run("/bin/bash", [repo + "/scripts/stop-ai-context.sh"])
        refreshStatus()
    }

    @objc private func quitApp() { NSApp.terminate(nil) }
}

let app = NSApplication.shared
let delegate = FM1MenuBar()
app.delegate = delegate
app.run()
