using System.Globalization;
using System.Text.Json.Nodes;

namespace OpenBlood.Model;

// The settings of the connected mouse as read from the service, the user's unsaved draft, and
// the `device.apply` commands that save the draft. Ported from the Linux app's DeviceSettings,
// which builds the same batches as the macOS app.
public sealed record Command(string Method, JsonObject Parameters)
{
    public JsonObject ToJson() => new() { ["method"] = Method, ["params"] = Parameters.DeepClone() };

    public bool Equals(Command? other) =>
        other is not null && Method == other.Method && JsonNode.DeepEquals(Parameters, other.Parameters);

    public override int GetHashCode() => Method.GetHashCode();
}

public sealed record LightingEffect(string Id, string Label);

public sealed class ServiceLimits
{
    public int CpiMin { get; private init; }
    public int CpiMax { get; private init; }
    public int CpiStep { get; private init; } = 1;
    public int[] ReportingRates { get; private init; } = [];
    // From the longest delay to the shortest, so faster responses are to the right.
    public int[] ButtonDelays { get; private init; } = [];
    public int[] CalibrationLevels { get; private init; } = [];
    public int[] BrightnessLevels { get; private init; } = [];
    public LightingEffect[] LightingEffects { get; private init; } = [];
    // Present from the service version with smooth-palette animations.
    public string[] LightingCurves { get; private init; } = [];
    public LightingPreset[] LightingPresets { get; private init; } = [];

    // The service limits cover every sensor. The mouse's own sensor and rates, maxCpi from
    // cpi.get and maxHz from reportingRate.get, can stop lower.
    public static ServiceLimits Parse(JsonObject? limits, int? maxCpi = null, int? maxHz = null)
    {
        static int[] Range(JsonNode? limit) => limit is JsonObject range
            ? Enumerable.Range(range["min"]!.GetValue<int>(), range["max"]!.GetValue<int>() - range["min"]!.GetValue<int>() + 1).ToArray()
            : [];
        var cpi = limits?["cpi"] as JsonObject;
        return new ServiceLimits
        {
            CpiMin = cpi?["min"]?.GetValue<int>() ?? 0,
            CpiMax = Math.Min(cpi?["max"]?.GetValue<int>() ?? 0, maxCpi ?? int.MaxValue),
            CpiStep = Math.Max(1, cpi?["step"]?.GetValue<int>() ?? 1),
            ReportingRates = (limits?["reportingRates"] as JsonArray)?.Select(rate => rate!.GetValue<int>())
                .Where(rate => rate <= (maxHz ?? int.MaxValue)).ToArray() ?? [],
            ButtonDelays = Enumerable.Reverse(Range(limits?["buttonDelayMs"])).ToArray(),
            CalibrationLevels = Range(limits?["calibrationLevel"]),
            BrightnessLevels = Range(limits?["brightness"]),
            LightingEffects = (limits?["lightingEffects"] as JsonArray)?
                .Select(effect => new LightingEffect(effect!["id"]!.GetValue<string>(), effect["label"]!.GetValue<string>())).ToArray() ?? [],
            LightingCurves = (limits?["lightingCurves"] as JsonArray)?.Select(curve => curve!.GetValue<string>()).ToArray() ?? [],
            LightingPresets = (limits?["lightingPresets"] as JsonArray)?.OfType<JsonObject>()
                .Select(preset => LightingAnimation.FromJson(preset["animation"]) is { } animation
                    ? new LightingPreset(preset["id"]!.GetValue<string>(), preset["label"]!.GetValue<string>(), animation)
                    : null)
                .OfType<LightingPreset>().ToArray() ?? [],
        };
    }
}

// The service replies that DeviceSettings is built from. Full Key Programming reads Presets and
// Trigger, and Left Click Programming reads Clicks.
public sealed class DeviceReadback
{
    public JsonObject Info { get; init; } = new();
    public JsonObject? Cpi { get; init; }
    public JsonObject? Rate { get; init; }
    public JsonObject? Delay { get; init; }
    public JsonObject? Calibration { get; init; }
    public JsonObject? Lighting { get; init; }
    public JsonObject? Buttons { get; init; }
    public JsonObject? Presets { get; init; }
    public JsonObject? Trigger { get; init; }
    public JsonObject? Clicks { get; init; }
    public JsonObject? ButtonActions { get; init; }
}

public readonly record struct CpiAxes(int X, int Y);

public sealed record CpiPreset(int Number, bool? Enabled, CpiAxes? Axes)
{
    public string Display => Axes is not { } axes ? "—"
        : axes.X == axes.Y ? Format(axes.X) : $"{Format(axes.X)} × {Format(axes.Y)}";

    public static string Format(int value) => value.ToString("N0", CultureInfo.CurrentCulture);
}

// The CPI table that the mouse uses, with the edited presets and the active and startup
// selections.
public sealed class ResolutionSettings
{
    private sealed record Draft(List<CpiPreset> Presets, int? Active, int Startup, HashSet<int> Unlinked);

    private List<CpiPreset> _savedPresets = [];
    private int _savedStartup = 1;
    private Draft? _submitted;
    private List<CpiPreset> _presets = [];
    private int? _active;
    private int _startup = 1;
    private HashSet<int> _unlinked = [];

    public bool Writable { get; private set; }
    public int? SavedActive { get; private set; }
    public int Selected { get; private set; } = 1;
    public IReadOnlyList<CpiPreset> Presets => _presets;

    public static ResolutionSettings? Parse(JsonObject cpi)
    {
        var source = cpi["source"]?.GetValue<string>();
        if (source is not ("custom" or "factory") || cpi[source] is not JsonObject table || table["presets"] is not JsonArray { Count: > 0 } presets)
        {
            return null;
        }
        var settings = new ResolutionSettings();
        foreach (var value in presets)
        {
            var axes = value!["axes"] as JsonObject;
            settings._savedPresets.Add(new CpiPreset(
                value["number"]!.GetValue<int>(),
                value["enabled"] is JsonValue enabled && enabled.TryGetValue<bool>(out var on) ? on : null,
                axes is null ? null : new CpiAxes(axes["x"]!.GetValue<int>(), axes["y"]!.GetValue<int>())));
        }
        // The engine creates the custom record from the factory one on the first edit.
        settings.Writable = true;
        settings.SavedActive = cpi["activePreset"] is JsonValue active && active.TryGetValue<int>(out var number) ? number : null;
        settings._savedStartup = table["startupPreset"]?.GetValue<int>() ?? 1;
        settings._presets = [.. settings._savedPresets];
        settings._active = settings.SavedActive;
        settings._startup = settings._savedStartup;
        settings.Selected = settings._presets.Any(preset => preset.Number == settings.SavedActive)
            ? settings.SavedActive!.Value : settings._presets[0].Number;
        return settings;
    }

    public CpiPreset? ActivePreset => _savedPresets.FirstOrDefault(preset => preset.Number == SavedActive);
    public CpiPreset? SelectedPreset => _presets.FirstOrDefault(preset => preset.Number == Selected);

    public bool Linked => SelectedPreset is { Axes: { } axes } && !_unlinked.Contains(Selected) && axes.X == axes.Y;

    // The selected preset is the one the mouse uses now.
    public bool SelectedIsActive => _active == Selected && (!Writable || _startup == Selected);

    public bool CanMakeActive => SelectedPreset?.Enabled != false && !SelectedIsActive;

    public void Select(int preset)
    {
        if (_presets.Any(candidate => candidate.Number == preset))
        {
            Selected = preset;
        }
    }

    public void UpdateAxes(CpiAxes axes)
    {
        var index = _presets.FindIndex(preset => preset.Number == Selected);
        if (index >= 0)
        {
            _presets[index] = _presets[index] with { Axes = axes };
        }
    }

    public void SetLinked(bool linked)
    {
        if (SelectedPreset is not { Axes: { } axes })
        {
            return;
        }
        if (linked)
        {
            _unlinked.Remove(Selected);
            UpdateAxes(new CpiAxes(axes.X, axes.X));
        }
        else
        {
            _unlinked.Add(Selected);
        }
    }

    public void MakeActive()
    {
        _active = Selected;
        if (Writable)
        {
            _startup = Selected;
        }
    }

    public void Revert()
    {
        if (_submitted is { } submitted)
        {
            _presets = [.. submitted.Presets];
            _active = submitted.Active;
            _startup = submitted.Startup;
            _unlinked = [.. submitted.Unlinked];
        }
        else
        {
            _presets = [.. _savedPresets];
            _active = SavedActive;
            _startup = _savedStartup;
            _unlinked.Clear();
        }
    }

    public bool HasNewEdits => _submitted is { } submitted &&
        (!_presets.SequenceEqual(submitted.Presets) || _active != submitted.Active || _startup != submitted.Startup);

    public void BeginApply() => _submitted = new Draft([.. _presets], _active, _startup, [.. _unlinked]);

    public void FinishApply(ResolutionSettings? readback)
    {
        var submitted = _submitted;
        _submitted = null;
        if (submitted is null || readback is null)
        {
            return;
        }
        // Keep axes edited after submission over the values read back from the device.
        var edited = new Dictionary<int, CpiAxes>();
        foreach (var preset in _presets)
        {
            var previous = submitted.Presets.FirstOrDefault(candidate => candidate.Number == preset.Number)?.Axes;
            if (preset.Axes is { } axes && preset.Axes != previous)
            {
                edited[preset.Number] = axes;
            }
        }
        _savedPresets = [.. readback._savedPresets];
        _presets = _savedPresets.Select(preset => edited.TryGetValue(preset.Number, out var axes) ? preset with { Axes = axes } : preset).ToList();
        SavedActive = readback.SavedActive;
        _savedStartup = readback._savedStartup;
        if (_active == submitted.Active)
        {
            _active = SavedActive;
        }
        if (_startup == submitted.Startup)
        {
            _startup = _savedStartup;
        }
        if (SelectedPreset is null)
        {
            Selected = readback.Selected;
        }
    }

    public List<Command> Edits()
    {
        var commands = new List<Command>();
        foreach (var (preset, previous) in _presets.Zip(_savedPresets))
        {
            if (preset.Axes is { } axes && preset.Axes != previous.Axes)
            {
                commands.Add(new("cpi.set", new() { ["preset"] = preset.Number, ["x"] = axes.X, ["y"] = axes.Y }));
            }
        }
        if (_startup != _savedStartup)
        {
            commands.Add(new("cpi.setStartup", new() { ["preset"] = _startup }));
        }
        if (_active != SavedActive && _active is { } active)
        {
            commands.Add(new("cpi.select", new() { ["preset"] = active }));
        }
        return commands;
    }

    public ResolutionSettings Copy() => (ResolutionSettings)MemberwiseClone();
}

public sealed class SettingsDraft
{
    public int ButtonProfile = 1;
    // Empty when no input switches to the next button profile.
    public string CycleButton = "";
    public Dictionary<int, Dictionary<string, ButtonAssignment>> Assignments = [];
    public int? ReportingRate;
    public int? KeyResponse;
    public int? CalibrationLevel;
    // False selects the sensor's default calibration; the level is then unused.
    public bool CalibrationManual = true;
    public int? Brightness;
    public string? LightingEffect;
    // Only with the smooth-palette firmware patch.
    public LightingAnimation? LightingAnimation;
    // Only with the wheel-color firmware patch: slots 1, 2, and 3 as lowercase RRGG00.
    public string[]? WheelColors;
    public Dictionary<string, string> ClickActions = [];
    public bool SwapsButtons;

    public SettingsDraft Clone()
    {
        var copy = (SettingsDraft)MemberwiseClone();
        copy.Assignments = Assignments.ToDictionary(entry => entry.Key, entry => new Dictionary<string, ButtonAssignment>(entry.Value));
        copy.ClickActions = new Dictionary<string, string>(ClickActions);
        copy.LightingAnimation = LightingAnimation?.Clone();
        copy.WheelColors = (string[]?)WheelColors?.Clone();
        return copy;
    }

    public bool SameWheelColors(SettingsDraft other) =>
        WheelColors is null ? other.WheelColors is null : other.WheelColors is not null && WheelColors.SequenceEqual(other.WheelColors);

    public bool SameAs(SettingsDraft other) =>
        ButtonProfile == other.ButtonProfile && CycleButton == other.CycleButton && ReportingRate == other.ReportingRate &&
        KeyResponse == other.KeyResponse && CalibrationLevel == other.CalibrationLevel && CalibrationManual == other.CalibrationManual &&
        Brightness == other.Brightness && LightingEffect == other.LightingEffect && Equals(LightingAnimation, other.LightingAnimation) &&
        SameWheelColors(other) && SwapsButtons == other.SwapsButtons &&
        ClickActions.Count == other.ClickActions.Count && !ClickActions.Except(other.ClickActions).Any() &&
        Assignments.Count == other.Assignments.Count && Assignments.All(entry =>
            other.Assignments.TryGetValue(entry.Key, out var bindings) && bindings.Count == entry.Value.Count &&
            !entry.Value.Except(bindings).Any());
}

public sealed partial class DeviceSettings
{
    private static readonly string[] ClickInputs = ["N", "3"];
    public static readonly string[] EditableClickActions = ["double-hit", "triple-hit", "four-combos", "right-click"];
    private static readonly string[] StockNeonPalette = ["ff0000", "00ff00", "ffff00", "0000ff", "00ffff", "ff00ff", "ffffff"];
    // With the animation patch, the Breathing effect plays an animation: a preset or the user's own.
    private const string AnimationEffect = "breathing";
    private const string PresetPrefix = "preset:";
    public const string CustomAnimation = "custom-animation";

    // The colors Neon Glare cycles through: the firmware's palette, or the profile colors with a palette patch.
    private readonly string[] _neonPalette = StockNeonPalette;

    private ResolutionSettings? _resolution;
    private SettingsDraft _saved;
    private SettingsDraft? _submitted;
    private SettingsDraft _draft;
    private Dictionary<int, JsonObject> _buttonTables = [];

    // Raised after every edit, so the views redraw.
    public event Action? Changed;

    public ServiceLimits Limits { get; }
    public int EnabledButtonProfiles { get; private set; }
    // Only Full Key Programming has button profiles to select.
    public bool UsesButtonProfiles { get; }
    // The engine creates the custom button record on the first edit in either mode, so the buttons,
    // Key Response, lighting, and click assignments are editable with factory settings.
    public bool EditableButtons { get; private set; }
    public bool CustomClicks { get; private set; }

    public DeviceSettings(DeviceReadback readback)
    {
        ButtonCatalog.Load(readback.ButtonActions);
        Limits = ServiceLimits.Parse(readback.Info["limits"] as JsonObject,
            readback.Cpi?["maxCpi"]?.GetValue<int>(), readback.Rate?["maxHz"]?.GetValue<int>());
        if (readback.Cpi is { } cpi)
        {
            _resolution = ResolutionSettings.Parse(cpi);
        }
        var buttons = readback.Buttons ?? new JsonObject();
        var clicks = readback.Clicks ?? new JsonObject();
        var custom = clicks["custom"] as JsonObject ?? new JsonObject();
        EnabledButtonProfiles = readback.Presets?["enabledCount"]?.GetValue<int>() ?? 0;
        UsesButtonProfiles = readback.Presets is not null;
        EditableButtons = readback.Buttons is not null;
        CustomClicks = custom["enabled"]?.GetValue<bool>() ?? false;
        var profile = buttons["preset"]?.GetValue<int>() ?? 1;
        if (readback.Buttons is not null)
        {
            _buttonTables[profile] = buttons;
        }

        var draft = new SettingsDraft { ButtonProfile = profile };
        if (readback.Trigger?["input"]?.GetValue<string>() is { } trigger && ButtonCatalog.Input(trigger) is not null)
        {
            draft.CycleButton = trigger;
        }
        if (readback.Rate is { } rate)
        {
            draft.ReportingRate = Number(rate["savedHz"]) ?? Number(rate["activeHz"]);
        }
        if (readback.Delay is { } delay)
        {
            draft.KeyResponse = Number(delay["milliseconds"]);
        }
        if (readback.Calibration is { } calibration)
        {
            var reading = calibration["saved"] as JsonObject ?? calibration["active"] as JsonObject;
            draft.CalibrationLevel = Number(reading?["level"]);
            draft.CalibrationManual = reading?["manual"]?.GetValue<bool>() ?? true;
        }
        if (readback.Lighting is { } lighting)
        {
            draft.Brightness = Number(lighting["savedBrightness"]) ?? Number(lighting["activeBrightness"]);
            draft.LightingEffect = lighting["savedEffect"]?.GetValue<string>();
            draft.LightingAnimation = LightingAnimation.Saved(lighting, Limits.LightingPresets);
            if (lighting["wheelColorPatch"]?.GetValue<bool>() == true && lighting["wheelColors"] is JsonArray { Count: 3 } wheel)
            {
                draft.WheelColors = wheel.Select(color => color!.GetValue<string>().ToLowerInvariant()).ToArray();
            }
            if (lighting["smoothPalettePatch"]?.GetValue<bool>() == true && lighting["savedPalette"] is JsonArray { Count: 7 } palette)
            {
                _neonPalette = palette.Select(color => color!.GetValue<string>()).ToArray();
            }
        }
        var assignments = CustomClicks ? custom["assignments"] as JsonObject : clicks["factory"] as JsonObject;
        foreach (var (input, action) in assignments ?? new JsonObject())
        {
            draft.ClickActions[input] = action!.GetValue<string>();
        }
        draft.SwapsButtons = CustomClicks && (custom["swapped"]?.GetValue<bool>() ?? false);
        _draft = draft;
        _saved = draft.Clone();
    }

    private static int? Number(JsonNode? value) => value is JsonValue number && number.TryGetValue<int>(out var result) ? result : null;

    private void Update(Action change)
    {
        change();
        Changed?.Invoke();
    }

    public bool HasChanges => _submitted is null ? Edits().Count > 0 : !_draft.SameAs(_submitted) || _resolution?.HasNewEdits == true;

    public int ButtonProfile => _draft.ButtonProfile;
    public string CycleButton => _draft.CycleButton;

    public int? ReportingRate
    {
        get => _draft.ReportingRate;
        set => Update(() => _draft.ReportingRate = value);
    }

    public int? KeyResponse
    {
        get => _draft.KeyResponse;
        set => Update(() => _draft.KeyResponse = value);
    }

    // Selecting a level also selects manual calibration.
    public int? CalibrationLevel
    {
        get => _draft.CalibrationLevel;
        set => Update(() =>
        {
            _draft.CalibrationLevel = value;
            _draft.CalibrationManual = true;
        });
    }

    public bool CalibrationDefault
    {
        get => !_draft.CalibrationManual;
        set => Update(() => _draft.CalibrationManual = !value);
    }

    public int? Brightness
    {
        get => _draft.Brightness;
        set => Update(() => _draft.Brightness = value);
    }

    public string? LightingEffect
    {
        get => _draft.LightingEffect;
        set => Update(() => _draft.LightingEffect = value);
    }

    // The scroll wheel slots as RRGG00, or null without the wheel-color patch.
    public IReadOnlyList<string>? WheelColors => _draft.WheelColors;

    public void SetWheelColor(int slot, string color)
    {
        var value = color.ToLowerInvariant();
        if (_draft.WheelColors is { } colors && slot >= 0 && slot < colors.Length && WheelColorPattern().IsMatch(value) && colors[slot] != value)
        {
            Update(() => colors[slot] = value);
        }
    }

    [System.Text.RegularExpressions.GeneratedRegex("^[0-9a-f]{4}00$")]
    private static partial System.Text.RegularExpressions.Regex WheelColorPattern();

    public bool HasAnimations => _draft.LightingAnimation is not null;
    public LightingAnimation? Animation => _draft.LightingAnimation;
    public bool EditableAnimation => _draft.LightingAnimation is not null && _draft.LightingEffect == AnimationEffect;

    // The Effect menu: with the smooth-palette patch, the animation presets and Custom Animation
    // take the place of Breathing. A null value is a separator.
    public List<(string Title, string? Value)> EffectChoices()
    {
        var choices = new List<(string, string?)>();
        if (_draft.LightingEffect is { } current && Limits.LightingEffects.All(effect => effect.Id != current))
        {
            choices.Add((current, current));
        }
        foreach (var effect in Limits.LightingEffects.Where(effect => !HasAnimations || effect.Id != AnimationEffect))
        {
            choices.Add((effect.Label, effect.Id));
        }
        if (HasAnimations)
        {
            choices.Add(("", null));
            choices.AddRange(Limits.LightingPresets.Select(preset => (preset.Label, (string?)(PresetPrefix + preset.Id))));
            choices.Add(("", null));
            choices.Add(("Custom Animation", CustomAnimation));
        }
        return choices;
    }

    public string? EffectChoice
    {
        get
        {
            if (!EditableAnimation)
            {
                return _draft.LightingEffect;
            }
            var preset = Limits.LightingPresets.FirstOrDefault(preset => preset.Animation.Shows(_draft.LightingAnimation!));
            return preset is null ? CustomAnimation : PresetPrefix + preset.Id;
        }
    }

    // Selects a stock effect, a preset, or Custom Animation. Returns true when the editor should open.
    public bool ChooseEffect(string choice)
    {
        if (choice.StartsWith(PresetPrefix, StringComparison.Ordinal))
        {
            var preset = Limits.LightingPresets.FirstOrDefault(preset => PresetPrefix + preset.Id == choice);
            if (preset is not null && _draft.LightingAnimation is { } animation)
            {
                // A preset replaces the half of the animation it uses and keeps the other.
                Update(() =>
                {
                    animation.Use(preset.Animation);
                    _draft.LightingEffect = AnimationEffect;
                });
            }
            return false;
        }
        if (choice == CustomAnimation)
        {
            Update(() => _draft.LightingEffect = AnimationEffect);
            return true;
        }
        LightingEffect = choice;
        return false;
    }

    // Takes the edited animation and selects it.
    public void SetAnimation(LightingAnimation animation)
    {
        if (HasAnimations)
        {
            Update(() =>
            {
                _draft.LightingAnimation = animation.Clone();
                _draft.LightingEffect = AnimationEffect;
            });
        }
    }

    // The draft animation with a preset applied, for the sample screens.
    public LightingAnimation? PresetAnimation(string id)
    {
        var animation = _draft.LightingAnimation?.Clone();
        if (animation is not null && Limits.LightingPresets.FirstOrDefault(preset => preset.Id == id) is { } preset)
        {
            animation.Use(preset.Animation);
        }
        return animation;
    }

    // The curves the Lighting panel shows: the animation, or those of a stock effect.
    public LightingAnimation? ShownAnimation()
    {
        if (EditableAnimation)
        {
            return _draft.LightingAnimation;
        }
        var yellow = Enumerable.Repeat("ffff00", 7).ToArray();
        // Neon Glare steps through its palette and brightens and dims each color once. Without a
        // host color, Constant Light and Breathing use ff ff 00.
        return _draft.LightingEffect switch
        {
            "neon-glare" => new LightingAnimation { Wave = "triangle", Palette = _neonPalette },
            "constant" => new LightingAnimation { Wave = LightingAnimation.Fade, Palette = yellow },
            AnimationEffect => new LightingAnimation { Wave = "triangle", Palette = yellow },
            _ => null,
        };
    }

    public bool SwapsButtons
    {
        get => _draft.SwapsButtons;
        set => Update(() => _draft.SwapsButtons = value);
    }

    public ResolutionSettings? Resolution => _resolution;
    public bool ResolutionWritable => _resolution?.Writable == true;

    public string ActiveCpiDisplay => _resolution?.ActivePreset?.Display ?? "—";

    public void SelectCpiPreset(int preset) => Update(() => _resolution?.Select(preset));

    public void SetSelectedAxes(int x, int y)
    {
        if (_resolution is { Writable: true, SelectedPreset.Axes: not null })
        {
            Update(() => _resolution.UpdateAxes(new CpiAxes(x, y)));
        }
    }

    public bool CpiLinked
    {
        get => _resolution?.Linked == true;
        set => Update(() => _resolution?.SetLinked(value));
    }

    public void MakeActive() => Update(() => _resolution?.MakeActive());

    public ButtonAssignment Assignment(string input, int profile)
    {
        if (input == _draft.CycleButton)
        {
            return ButtonAssignment.ProfileCycle;
        }
        if (_draft.Assignments.TryGetValue(profile, out var bindings) && bindings.TryGetValue(input, out var pending))
        {
            return pending;
        }
        if (input == _saved.CycleButton)
        {
            return ButtonAssignment.Unassigned;
        }
        if (!_buttonTables.TryGetValue(profile, out var table) || table["inputs"]?[input] is not JsonObject binding)
        {
            return ButtonAssignment.FromStored("—");
        }
        if (Number(binding["keyboardUsage"]) is { } usage)
        {
            return ButtonAssignment.Keyboard(usage);
        }
        if (binding["keyboardShortcut"] is JsonObject shortcut && Number(shortcut["usage"]) is { } shortcutUsage)
        {
            var names = (shortcut["modifiers"] as JsonArray ?? []).OfType<JsonValue>().Select(name => name.GetValue<string>());
            return ButtonAssignment.Keyboard(shortcutUsage, KeyCodes.Modifiers(names));
        }
        if (ButtonCatalog.SensitivityCommand(binding["cpiAction"]?.GetValue<string>()) is { } command)
        {
            return ButtonAssignment.FromCommand(command);
        }
        return ButtonAssignment.FromStored(binding["label"]?.GetValue<string>() ?? "");
    }

    public ButtonAssignment Assignment(string input) => Assignment(input, _draft.ButtonProfile);

    // Whether Full Key Programming lets the user edit this input in the selected profile.
    public bool CanEdit(string input) =>
        EditableButtons && ButtonCatalog.CanEditInput(input, _draft.ButtonProfile) && input != _draft.CycleButton;

    public void Assign(string input, ButtonAssignment assignment, int? profile = null) => Update(() =>
    {
        if (assignment.Kind == AssignmentKind.ProfileCycle)
        {
            _draft.CycleButton = input;
            foreach (var bindings in _draft.Assignments.Values)
            {
                bindings.Remove(input);
            }
        }
        else
        {
            var target = profile ?? _draft.ButtonProfile;
            if (!_draft.Assignments.TryGetValue(target, out var bindings))
            {
                _draft.Assignments[target] = bindings = [];
            }
            bindings[input] = assignment;
        }
    });

    public string ClickAction(string input) => _draft.ClickActions.GetValueOrDefault(input, "");

    public void SetClickAction(string input, string action)
    {
        if (ClickInputs.Contains(input) && EditableClickActions.Contains(action))
        {
            Update(() => _draft.ClickActions[input] = action);
        }
    }

    public bool HasButtonTable(int profile) => _buttonTables.ContainsKey(profile);

    public void AddButtonTable(JsonObject table) => Update(() => _buttonTables[table["preset"]?.GetValue<int>() ?? 1] = table);

    public void SetButtonProfile(int profile) => Update(() => _draft.ButtonProfile = profile);

    public List<Command> Edits()
    {
        var commands = _resolution?.Edits() ?? [];
        void NumberEdit(string method, string key, int? current, int? previous)
        {
            if (current != previous && current is { } value)
            {
                commands.Add(new(method, new() { [key] = value }));
            }
        }
        NumberEdit("reportingRate.set", "hertz", _draft.ReportingRate, _saved.ReportingRate);
        NumberEdit("buttonDelay.set", "milliseconds", _draft.KeyResponse, _saved.KeyResponse);
        if (!_draft.CalibrationManual)
        {
            if (_saved.CalibrationManual)
            {
                commands.Add(new("calibration.setDefault", new()));
            }
        }
        else
        {
            NumberEdit("calibration.set", "level", _draft.CalibrationLevel, _saved.CalibrationManual ? _saved.CalibrationLevel : null);
        }
        NumberEdit("lighting.setBrightness", "level", _draft.Brightness, _saved.Brightness);
        // The animation selects Breathing, so a different effect chosen afterwards comes next.
        if (_draft.LightingAnimation is { } animation && _saved.LightingAnimation is { } savedAnimation && !animation.Shows(savedAnimation))
        {
            commands.Add(new("lighting.setAnimation", animation.ToJson()));
        }
        if (_draft.LightingEffect != _saved.LightingEffect && _draft.LightingEffect is { } effect)
        {
            commands.Add(new("lighting.setEffect", new() { ["effect"] = effect }));
        }
        if (_draft.WheelColors is { } wheelColors && !_draft.SameWheelColors(_saved))
        {
            commands.Add(new("lighting.setWheelColors", new() { ["colors"] = new JsonArray(wheelColors.Select(color => JsonValue.Create(color)).ToArray<JsonNode?>()) }));
        }
        if (_draft.CycleButton != _saved.CycleButton && _draft.CycleButton.Length > 0)
        {
            commands.Add(new("buttons.setTrigger", new() { ["input"] = _draft.CycleButton }));
        }
        var selected = _saved.ButtonProfile;
        foreach (var (profile, bindings) in _draft.Assignments.OrderBy(entry => entry.Key))
        {
            var assignments = new List<Command>();
            foreach (var input in ButtonCatalog.Inputs)
            {
                if (bindings.TryGetValue(input.Id, out var assignment) && assignment.WireAction() is { } action)
                {
                    assignments.Add(new("buttons.assign", new() { ["input"] = input.Id, ["action"] = action }));
                }
            }
            if (assignments.Count > 0)
            {
                if (UsesButtonProfiles)
                {
                    commands.Add(new("buttons.selectPreset", new() { ["preset"] = profile }));
                }
                commands.AddRange(assignments);
                selected = profile;
            }
        }
        if (UsesButtonProfiles && selected != _draft.ButtonProfile)
        {
            commands.Add(new("buttons.selectPreset", new() { ["preset"] = _draft.ButtonProfile }));
        }
        foreach (var input in ClickInputs)
        {
            if (_draft.ClickActions.TryGetValue(input, out var current) &&
                (!_saved.ClickActions.TryGetValue(input, out var previous) || current != previous))
            {
                commands.Add(new("click.assign", new() { ["input"] = input, ["action"] = current }));
            }
        }
        if (_draft.SwapsButtons != _saved.SwapsButtons)
        {
            commands.Add(new("click.swap", new() { ["enabled"] = _draft.SwapsButtons }));
        }
        return commands;
    }

    public void Revert() => Update(() =>
    {
        _draft = (_submitted ?? _saved).Clone();
        _resolution?.Revert();
    });

    public void BeginApply() => Update(() =>
    {
        _submitted = _draft.Clone();
        _resolution?.BeginApply();
    });

    // Takes the device readback, keeping the edits made while the write ran.
    public void FinishApply(DeviceSettings? readback) => Update(() =>
    {
        _resolution?.FinishApply(readback?._resolution);
        var submitted = _submitted;
        _submitted = null;
        if (submitted is null || readback is null)
        {
            return;
        }
        var updated = readback._draft.Clone();
        if (_draft.CycleButton != submitted.CycleButton) updated.CycleButton = _draft.CycleButton;
        if (_draft.ReportingRate != submitted.ReportingRate) updated.ReportingRate = _draft.ReportingRate;
        if (_draft.KeyResponse != submitted.KeyResponse) updated.KeyResponse = _draft.KeyResponse;
        if (_draft.CalibrationLevel != submitted.CalibrationLevel) updated.CalibrationLevel = _draft.CalibrationLevel;
        if (_draft.CalibrationManual != submitted.CalibrationManual) updated.CalibrationManual = _draft.CalibrationManual;
        if (_draft.Brightness != submitted.Brightness) updated.Brightness = _draft.Brightness;
        if (_draft.LightingEffect != submitted.LightingEffect) updated.LightingEffect = _draft.LightingEffect;
        if (!Equals(_draft.LightingAnimation, submitted.LightingAnimation)) updated.LightingAnimation = _draft.LightingAnimation?.Clone();
        if (!_draft.SameWheelColors(submitted)) updated.WheelColors = (string[]?)_draft.WheelColors?.Clone();
        if (_draft.SwapsButtons != submitted.SwapsButtons) updated.SwapsButtons = _draft.SwapsButtons;
        foreach (var (input, action) in _draft.ClickActions)
        {
            if (!submitted.ClickActions.TryGetValue(input, out var previous) || previous != action)
            {
                updated.ClickActions[input] = action;
            }
        }
        foreach (var (profile, bindings) in _draft.Assignments)
        {
            foreach (var (input, action) in bindings)
            {
                if (!submitted.Assignments.TryGetValue(profile, out var previous) || !previous.TryGetValue(input, out var old) || old != action)
                {
                    if (!updated.Assignments.TryGetValue(profile, out var target))
                    {
                        updated.Assignments[profile] = target = [];
                    }
                    target[input] = action;
                }
            }
        }
        if (ResolutionWritable != readback.ResolutionWritable)
        {
            _resolution = readback._resolution;
        }
        EnabledButtonProfiles = readback.EnabledButtonProfiles;
        EditableButtons = readback.EditableButtons;
        CustomClicks = readback.CustomClicks;
        _buttonTables = readback._buttonTables;
        _saved = readback._saved;
        _draft = updated;
    });

    // A button profile the user switched to while the write ran.
    public int? ProfileSelectedDuringApply =>
        _submitted is null || _submitted.ButtonProfile == _draft.ButtonProfile ? null : _draft.ButtonProfile;

    public static string ClickActionTitle(string action) => action switch
    {
        "double-hit" => "Double click",
        "triple-hit" => "Triple click",
        "four-combos" => "Four clicks",
        "right-click" => "Right click",
        "none" => "No action",
        _ => "Unknown",
    };
}
