# Windows COM service

`open-blood-service.exe` carries the engine's JSON
[service protocol](../../../../docs/service-protocol.md) for the
[Windows app](../../../interface/gui/windows/README.md) as an out-of-process
COM server. Windows starts it when a client creates the `OpenBloodService`
class and lets it exit 60 seconds after the last client released it, as
the session bus does with the D-Bus service on Linux.

| Item | Value |
| --- | --- |
| Class `OpenBloodService` | `{EF7508CB-6268-425E-A224-F7535028390E}` |
| Interface `IOpenBloodService` | `{D129B6BA-D1B6-448F-9EF9-0D5B311148D3}` |
| Type library | `{400B4E8E-4896-40EA-8AD1-4FCB7D3838EC}`, version 1.0 |

`IOpenBloodService::Request(BSTR request)` takes one request and returns
the response, both UTF-16 text of the version 1 JSON protocol. The
interface in [OpenBloodService.idl](OpenBloodService.idl) is OLE
Automation compatible. MIDL compiles its type library into the executable,
and Windows marshals the calls between processes from it, so no proxy DLL
is needed. Any COM client can call the service, including scripts.

COM delivers calls on its own threads. The service runs them one at a time
on one worker thread, as `handleServiceRequest` asks.

```powershell
open-blood-service.exe --register
open-blood-service.exe --call '{"version":1,"method":"devices.scan"}'
open-blood-service.exe --unregister
```

The [app package](../../../interface/gui/windows/Package.appxmanifest)
declares the class, the interface, and the type library, so installing
the app registers the service it carries. `--register` writes the same
registrations under `HKEY_CURRENT_USER\Software\Classes` for a service
outside a package, and `--unregister` removes them. `--call` sends one
request through COM and prints the response.

The service logs to `%LOCALAPPDATA%\OpenBlood\Logs`.
