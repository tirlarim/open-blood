# OpenBlood macOS XPC service

Build the `open_blood_xpc` target from the repository root and embed
`<build-directory>/OpenBloodCore.xpc` in your app's
`Contents/XPCServices/` directory. Sign the nested service with the app.
The service runs on demand in the host app's session.

```sh
./scripts/build.sh cmake-build-debug-native-apple open_blood_xpc
```

Debug and RelWithDebInfo builds put `OpenBloodCore.dSYM` next to the
binary in `OpenBloodCore.xpc/Contents/MacOS`, and the app embeds it with
the service. libbacktrace reads it there, so the stack traces in the
service's logs show source files and lines; without it they show
addresses only.

Import [`OpenBloodXPC.h`](OpenBloodXPC.h) in your app's bridging header.
Create a Foundation connection using the service bundle identifier.

```swift
let connection = NSXPCConnection(serviceName: "com.tirlarim.openblood.core")
connection.remoteObjectInterface = NSXPCInterface(with: OpenBloodXPC.self)
connection.resume()

let proxy = connection.remoteObjectProxyWithErrorHandler { @Sendable error in
    // Handle a lost or unavailable XPC connection.
    print(error)
} as! OpenBloodXPC

let request = Data(#"{"version":1,"method":"devices.scan"}"#.utf8)
proxy.sendRequest(request) { @Sendable response in
    // Decode the response and update UI state on the main actor.
    print(String(decoding: response, as: UTF8.self))
}
```

Keep the connection alive while the client uses it, then call
`invalidate()`. See [Apple's XPC bundling guide](https://developer.apple.com/library/archive/documentation/MacOSX/Conceptual/BPSystemStartup/Chapters/CreatingXPCServices.html).

## Request and response

The service carries the [service protocol](../../../../docs/service-protocol.md)
as `NSData`. The engine handles the requests; `Requests.cpp` only adds
Input Monitoring access to the host. A connection error is reported
through NSXPCConnection's proxy error handler.

On macOS, HID access can require Input Monitoring for the host app.
Use `inputMonitoringGranted` with the device state to guide the user to
System Settings when a mouse appears as `detected`. The host app can
request access with `CGRequestListenEventAccess()`, then reconnect to the
service after the user grants access.
[Apple's Input Monitoring settings](https://support.apple.com/guide/mac-help/mchl4cedafb6/mac)
