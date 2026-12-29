using System.Text.Json.Nodes;
using Microsoft.UI.Dispatching;
using OpenBlood.Service;

namespace OpenBlood.Model;

public enum ScreenKind
{
    Loading,
    Disconnected,
    MultipleDevices,
    Detected,
    Connected,
    Recovery,
    UnknownBootloader,
    ServiceUnavailable,
    Error,
}

public enum Operation
{
    None,
    Refresh,
    InspectProfile,
    Apply,
    Install,
    Calibrate,
}

public sealed record FirmwareImage(string ModelId, string ModelName, string Mode, string Filename, int Version, string[] Patches)
{
    // wheel-color contains smooth-palette, so an image that takes it installs both.
    public const string WheelColorPatch = "wheel-color";
    public const string SmoothPalettePatch = "smooth-palette";
    public string? AnimationPatch =>
        Patches.Contains(WheelColorPatch) ? WheelColorPatch : Patches.Contains(SmoothPalettePatch) ? SmoothPalettePatch : null;
    // Whether the lighting animation patch fits this image.
    public bool SupportsAnimations => AnimationPatch is not null;
    public bool SupportsWheelColors => AnimationPatch == WheelColorPatch;
    public string LightingFeatures => SupportsWheelColors ? "lighting animations and wheel colors" : "lighting animations";
    public string DisplayVersion => $"V{Version:X3}";
    public string Title => $"{DisplayVersion} · {DeviceController.ModeTitle(Mode)}";
}

public sealed record Screen(ScreenKind Kind, JsonObject? Device = null, string Detail = "", DeviceReadback? Readback = null, List<FirmwareImage>? Images = null)
{
    public List<FirmwareImage> FirmwareImages => Images ?? [];
    // Why the service could not repair the mouse before the reading.
    public string? RepairError { get; init; }
}

// Reads the connected mouse through the service and writes the user's changes. Ported from
// the Linux app's DeviceController. Service calls run off the UI thread one at a time,
// because calibration steps must reach the service in order.
public sealed class DeviceController
{
    private readonly SemaphoreSlim _serviceTurn = new(1, 1);
    private readonly DispatcherQueueTimer _poll;
    private int? _profileAfterApply;
    private bool _quitAfterWrite;

    public event Action? Changed;
    public event Action<string>? ErrorOccurred;
    public event Action<int>? CalibrationMeasured;
    public event Action<string>? CalibrationFailed;
    // Raised when the last write finished after the user asked to quit during it.
    public event Action? QuitReady;

    public Screen Screen { get; private set; } = new(ScreenKind.Loading);
    public DeviceSettings? Settings { get; private set; }
    public Operation Operation { get; private set; }

    public DeviceController(DispatcherQueue dispatcher)
    {
        _poll = dispatcher.CreateTimer();
        _poll.Interval = TimeSpan.FromSeconds(2);
        _poll.Tick += (_, _) => Refresh();
    }

    public bool Busy => Operation != Operation.None;
    public bool Writing => Operation is Operation.Apply or Operation.Install;
    // Refresh and firmware writes replace the settings, so the window waits for them.
    public bool BlocksWindow => Operation is Operation.Refresh or Operation.Install;
    public bool CanRefresh => !Busy;
    public bool CanApply => !Busy && Screen.Kind == ScreenKind.Connected && Settings?.HasChanges == true;

    public string ModelName => Screen.Kind == ScreenKind.Recovery && Screen.FirmwareImages.Count > 0
        ? Screen.FirmwareImages[0].ModelName
        : Screen.Device?["identity"]?["modelName"]?.GetValue<string>() ?? "";

    public string Mode => Screen.Device?["identity"]?["mode"]?.GetValue<string>() ?? "";

    public static string ModeTitle(string mode) => mode switch
    {
        "key" => "Full Key Programming",
        "click" => "Left Click Programming",
        _ => mode,
    };

    private int FirmwareVersionNumber => Screen.Device?["identity"]?["firmwareVersion"] is JsonValue value && value.TryGetValue<int>(out var number) ? number : -1;

    public string FirmwareVersion => FirmwareVersionNumber >= 0 ? $"V{FirmwareVersionNumber:X3}" : "";

    public bool IsCurrentImage(FirmwareImage image) => image.Mode == Mode && image.Version == FirmwareVersionNumber;

    public bool CanSwitchFirmware => Screen.Kind == ScreenKind.Connected && Screen.FirmwareImages.Any(image => !IsCurrentImage(image));

    private string ConnectionId => Screen.Device?["connectionId"]?.GetValue<string>() ?? "";

    private void SetOperation(Operation operation)
    {
        Operation = operation;
        Changed?.Invoke();
    }

    private void Show(Screen screen)
    {
        if (Settings is not null)
        {
            Settings.Changed -= OnSettingsChanged;
        }
        Settings = screen is { Kind: ScreenKind.Connected, Readback: { } readback } ? new DeviceSettings(readback) : null;
        if (Settings is not null)
        {
            Settings.Changed += OnSettingsChanged;
        }
        // Polling can find the same failure every two seconds.
        var repeated = Screen.Kind != ScreenKind.Connected && Screen.RepairError == screen.RepairError;
        Screen = screen;
        // A loader that has just appeared is not identified until its HID interface is ready.
        var waiting = screen.Kind is ScreenKind.Disconnected or ScreenKind.MultipleDevices or ScreenKind.Detected
            or ScreenKind.UnknownBootloader;
        if (waiting)
        {
            _poll.Start();
        }
        else
        {
            _poll.Stop();
        }
        Changed?.Invoke();
        if (screen.RepairError is { } error && !repeated)
        {
            ErrorOccurred?.Invoke(error);
        }
    }

    private void OnSettingsChanged() => Changed?.Invoke();

    private void ShowError(ServiceError error) =>
        Show(new Screen(error.Code == "service-unavailable" ? ScreenKind.ServiceUnavailable : ScreenKind.Error, Detail: error.Message));

    // Runs blocking service calls in order off the UI thread; the await returns to it.
    private async Task<T> InBackground<T>(Func<T> work)
    {
        await _serviceTurn.WaitAsync();
        try
        {
            return await Task.Run(work);
        }
        finally
        {
            _serviceTurn.Release();
        }
    }

    public async void Refresh()
    {
        if (!CanRefresh)
        {
            return;
        }
        SetOperation(Operation.Refresh);
        try
        {
            var screen = await InBackground(() => ReadScreen());
            Operation = Operation.None;
            Show(screen);
        }
        catch (ServiceFailure failure) when (failure.Error.Code == "device-busy")
        {
            // Another OpenBlood program holds the mouse; read again once it is done.
            SetOperation(Operation.None);
            await Task.Delay(1000);
            Refresh();
        }
        catch (ServiceFailure failure)
        {
            Operation = Operation.None;
            ShowError(failure.Error);
        }
    }

    public async void InspectProfile(int profile)
    {
        if (BlocksWindow || Settings is not { } settings)
        {
            return;
        }
        if (Operation == Operation.Apply)
        {
            _profileAfterApply = settings.HasButtonTable(profile) ? null : profile;
        }
        if (profile == settings.ButtonProfile)
        {
            return;
        }
        if (settings.HasButtonTable(profile))
        {
            settings.SetButtonProfile(profile);
            return;
        }
        if (Busy)
        {
            return;
        }
        SetOperation(Operation.InspectProfile);
        var device = Screen.Device;
        try
        {
            var table = await InBackground(() =>
            {
                VerifyConnection(device);
                return ServiceClient.Request("buttons.get", new() { ["preset"] = profile });
            });
            SetOperation(Operation.None);
            settings.AddButtonTable(table);
            settings.SetButtonProfile(profile);
        }
        catch (ServiceFailure failure)
        {
            SetOperation(Operation.None);
            ErrorOccurred?.Invoke(failure.Error.Message);
        }
    }

    public async void Apply()
    {
        if (Busy || Screen.Kind != ScreenKind.Connected || Settings is not { } settings)
        {
            return;
        }
        var commands = settings.Edits();
        if (commands.Count == 0)
        {
            return;
        }
        SetOperation(Operation.Apply);
        settings.BeginApply();
        var writes = new JsonArray(commands.Select(command => (JsonNode)command.ToJson()).ToArray());
        var id = ConnectionId;
        var mode = Mode;
        var (writeError, deviceBusy, readback) = await InBackground(() =>
        {
            ServiceError? error = null;
            try
            {
                if (id.Length == 0)
                {
                    throw Disconnected();
                }
                ServiceClient.Request("device.apply", new() { ["connectionId"] = id, ["commands"] = writes });
            }
            catch (ServiceFailure failure) when (failure.Error.Code == "device-busy")
            {
                return (failure.Error, true, (Screen?)null);
            }
            catch (ServiceFailure failure)
            {
                error = failure.Error;
            }
            try
            {
                return (error, false, (Screen?)ReadScreen(openConnection: id));
            }
            catch (ServiceFailure failure)
            {
                var both = error is null || error.Message == failure.Error.Message ? failure.Error : error with { Message = $"{error.Message}\n\n{failure.Error.Message}" };
                return (both, false, (Screen?)null);
            }
        });
        if (writeError is not null)
        {
            ErrorOccurred?.Invoke(writeError.Message);
        }
        int? profileToInspect = null;
        if (deviceBusy || readback is null)
        {
            // Nothing was written, or the readback failed: the edits stay for another try.
            settings.FinishApply(null);
        }
        else if (settings == Settings && readback.Kind == ScreenKind.Connected && id.Length > 0 &&
                 readback.Device?["connectionId"]?.GetValue<string>() == id &&
                 readback.Device["identity"]?["mode"]?.GetValue<string>() == mode)
        {
            profileToInspect = _profileAfterApply ?? settings.ProfileSelectedDuringApply;
            settings.FinishApply(new DeviceSettings(readback.Readback!));
            Screen = readback;
        }
        else
        {
            settings.FinishApply(null);
            Show(readback);
        }
        _profileAfterApply = null;
        FinishWrite();
        if (profileToInspect is { } profile && Screen.Kind == ScreenKind.Connected && Settings is not null &&
            profile >= 1 && profile <= Math.Max(1, Settings.EnabledButtonProfiles))
        {
            InspectProfile(profile);
        }
    }

    public void Revert()
    {
        _profileAfterApply = null;
        Settings?.Revert();
    }

    // With `animations`, the image gets the lighting animation patch when it fits.
    public async void InstallFirmware(FirmwareImage image, bool animations = false)
    {
        if (Busy)
        {
            return;
        }
        var recover = Screen.Kind == ScreenKind.Recovery;
        var id = ConnectionId;
        SetOperation(Operation.Install);
        var (installError, screen, readError) = await InBackground(() =>
        {
            ServiceError? error = null;
            try
            {
                if (id.Length == 0)
                {
                    throw Disconnected();
                }
                var parameters = new JsonObject
                {
                    ["modelId"] = image.ModelId,
                    ["mode"] = image.Mode,
                    ["version"] = image.Version,
                    ["connectionId"] = id,
                };
                if (animations && image.AnimationPatch is { } patch)
                {
                    parameters["patch"] = patch;
                }
                ServiceClient.Request(recover ? "firmware.recover" : "firmware.switch", parameters);
            }
            catch (ServiceFailure failure)
            {
                error = failure.Error;
            }
            try
            {
                return (error, (Screen?)ReadScreen(), (ServiceError?)null);
            }
            catch (ServiceFailure failure)
            {
                return (error, (Screen?)null, (ServiceError?)failure.Error);
            }
        });
        if (installError is not null)
        {
            ErrorOccurred?.Invoke(installError.Message);
        }
        Operation = Operation.None;
        if (screen is not null)
        {
            Show(screen);
        }
        else
        {
            ShowError(readError!);
        }
        FinishWrite();
    }

    public async void StartCalibration()
    {
        if (Busy || Screen.Kind != ScreenKind.Connected)
        {
            CalibrationFailed?.Invoke("Wait for the current mouse operation to finish, then try again.");
            return;
        }
        SetOperation(Operation.Calibrate);
        try
        {
            await InBackground(() => ServiceClient.Request("calibration.measureStart"));
        }
        catch (ServiceFailure failure) when (Operation == Operation.Calibrate)
        {
            SetOperation(Operation.None);
            CalibrationFailed?.Invoke(failure.Error.Message);
        }
    }

    public async void FinishCalibration()
    {
        if (Operation != Operation.Calibrate)
        {
            return;
        }
        try
        {
            var result = await InBackground(() => ServiceClient.Request("calibration.measureFinish"));
            if (Operation == Operation.Calibrate)
            {
                SetOperation(Operation.None);
                CalibrationMeasured?.Invoke(result["level"]!.GetValue<int>());
            }
        }
        catch (ServiceFailure failure) when (Operation == Operation.Calibrate)
        {
            SetOperation(Operation.None);
            CalibrationFailed?.Invoke(failure.Error.Message);
        }
    }

    public async void CancelCalibration()
    {
        if (Operation != Operation.Calibrate)
        {
            return;
        }
        SetOperation(Operation.None);
        try
        {
            await InBackground(() => ServiceClient.Request("calibration.measureCancel"));
        }
        catch (ServiceFailure)
        {
            // Nothing to undo: the measurement ended either way.
        }
    }

    // Returns false while a write runs; the app quits when it finishes.
    public bool RequestQuit()
    {
        if (!Writing)
        {
            return true;
        }
        _quitAfterWrite = true;
        return false;
    }

    private void FinishWrite()
    {
        SetOperation(Operation.None);
        if (_quitAfterWrite)
        {
            QuitReady?.Invoke();
        }
    }

    private static ServiceFailure Disconnected() =>
        new(new("disconnected", "The mouse connection changed. Refresh its settings and try again."));

    // WorkShop saves click presets and a Triple Fire that stop all key presses. Unless `repairs` is false,
    // the service replaces them first and restarts the mouse, which gives it a new connection. The
    // connection that is already open is not repaired: a restart would drop the edits made meanwhile.
    private static Screen ReadScreen(bool repairs = true, string openConnection = "")
    {
        var devices = ServiceClient.Request("devices.scan")["devices"] as JsonArray ?? [];
        if (devices.Count == 0)
        {
            return new Screen(ScreenKind.Disconnected);
        }
        if (devices.Count != 1)
        {
            return new Screen(ScreenKind.MultipleDevices);
        }
        var device = (JsonObject)devices[0]!.DeepClone();
        var state = device["state"]?.GetValue<string>();
        if (state == "detected")
        {
            return new Screen(ScreenKind.Detected, device, device["detail"]?.GetValue<string>() ?? "");
        }
        if (state == "bootloader")
        {
            var modelId = ServiceClient.Request("bootloader.identify")["modelId"]?.GetValue<string>();
            var images = modelId is null ? [] : FirmwareImages(modelId);
            return images.Count == 0
                ? new Screen(ScreenKind.UnknownBootloader, device,
                    $"Bootloader USB ID {device["vendorId"]?.GetValue<int>():X4}:{device["productId"]?.GetValue<int>():X4} · No verified firmware match. Bloody WorkShop can restore the mouse.")
                : new Screen(ScreenKind.Recovery, device, Images: images);
        }
        if (device["identity"] is not JsonObject identity || identity["mode"]?.GetValue<string>() is not { } mode)
        {
            throw new ServiceFailure(new("unsupported-firmware", "This firmware does not have a verified settings layout."));
        }
        if (repairs && (openConnection.Length == 0 || device["connectionId"]?.GetValue<string>() != openConnection))
        {
            try
            {
                if (ServiceClient.Request("buttons.repair")["changed"]?.GetValue<bool>() == true)
                {
                    return ReadScreen(repairs: false);
                }
            }
            catch (ServiceFailure failure) when (failure.Error.Code != "device-busy")
            {
                return ReadScreenAfterFailedRepair(failure);
            }
        }
        return new Screen(ScreenKind.Connected, device, Readback: ReadSettings(mode),
            Images: FirmwareImages(identity["modelId"]?.GetValue<string>() ?? ""));
    }

    private static Screen ReadScreenAfterFailedRepair(ServiceFailure failure)
    {
        try
        {
            return ReadScreen(repairs: false) with { RepairError = failure.Error.Message };
        }
        catch (ServiceFailure)
        {
            // Without a screen to show, the first failure is the reason.
            throw failure;
        }
    }

    private static List<FirmwareImage> FirmwareImages(string modelId)
    {
        var images = new List<FirmwareImage>();
        foreach (var value in ServiceClient.Request("firmware.catalog")["images"] as JsonArray ?? [])
        {
            if (value is JsonObject image && image["modelId"]?.GetValue<string>() == modelId)
            {
                images.Add(new(modelId, image["modelName"]!.GetValue<string>(), image["mode"]!.GetValue<string>(),
                    image["filename"]!.GetValue<string>(), image["version"]!.GetValue<int>(),
                    (image["patches"] as JsonArray)?.Select(patch => patch!.GetValue<string>()).ToArray() ?? []));
            }
        }
        return images.OrderBy(image => image.Mode == "key" ? 0 : 1).ThenByDescending(image => image.Version).ToList();
    }

    private static DeviceReadback ReadSettings(string mode)
    {
        var info = ServiceClient.Request("service.info");
        // Left Click Programming has one button table, and 1, N, and 3 select the click mode.
        var clicks = mode == "click";
        return new DeviceReadback
        {
            Info = info,
            Cpi = ServiceClient.Request("cpi.get"),
            Rate = ServiceClient.Request("reportingRate.get"),
            Delay = ServiceClient.Request("buttonDelay.get"),
            Calibration = ServiceClient.Request("calibration.get"),
            Lighting = ServiceClient.Request("lighting.get"),
            Buttons = ServiceClient.Request("buttons.get"),
            ButtonActions = ServiceClient.Request("buttons.catalog"),
            Presets = clicks ? null : ServiceClient.Request("buttons.presets"),
            Trigger = clicks ? null : ServiceClient.Request("buttons.trigger"),
            Clicks = clicks ? ServiceClient.Request("click.get") : null,
        };
    }

    private static void VerifyConnection(JsonObject? device)
    {
        var devices = ServiceClient.Request("devices.scan")["devices"] as JsonArray ?? [];
        var id = device?["connectionId"]?.GetValue<string>() ?? "";
        if (id.Length == 0 || devices.Count != 1 || devices[0]?["connectionId"]?.GetValue<string>() != id ||
            devices[0]?["state"]?.GetValue<string>() != device?["state"]?.GetValue<string>())
        {
            throw Disconnected();
        }
    }
}
