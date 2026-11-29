# OpenBlood D-Bus service

`open-blood-service` carries the [service protocol](../../../../docs/service-protocol.md)
on the user's session bus. The session bus starts it when a client first
calls it, and it exits after a minute without requests.

| | |
| --- | --- |
| Bus name | `com.tirlarim.OpenBlood` |
| Object path | `/com/tirlarim/OpenBlood` |
| Interface | `com.tirlarim.OpenBlood1` |
| Method | `Request(s request) → (s response)` |

The request and the response are the protocol's UTF-8 JSON strings. Use
a long call timeout: firmware recovery takes longer than the usual
25 seconds. Requests run one at a time on a dedicated HID thread. When the
calling client leaves the bus, its pending requests are cancelled at the
next safe point. The service uses sd-bus from `libsystemd`.

## Build and register

The Linux build produces `open-blood-service` next to `bloody` and an
activation file in `dbus-1/services/` of the build directory. Link that
file into your user's D-Bus services to run the service from the build:

```sh
./scripts/build.sh cmake-build-debug-native-linux-llvm open_blood_service
mkdir -p ~/.local/share/dbus-1/services
ln -sf "$PWD/cmake-build-debug-native-linux-llvm/dbus-1/services/com.tirlarim.OpenBlood.service" \
  ~/.local/share/dbus-1/services/
```

`cmake --install` places the service in `libexec/open-blood/` with an
activation file in `share/dbus-1/services/`, together with `bloody` and
the [udev rule](../../../../resources/packaging/linux/70-open-blood.rules).
`scripts/package-linux.sh` packages them with the app as a .deb or .rpm;
see [Linux packages](../../../../docs/building.md#linux-packages).

Try it with `busctl`:

```sh
busctl --user call com.tirlarim.OpenBlood /com/tirlarim/OpenBlood \
  com.tirlarim.OpenBlood1 Request s '{"version":1,"method":"devices.scan"}'
```

The service logs to `~/.local/state/open-blood/logs`.
