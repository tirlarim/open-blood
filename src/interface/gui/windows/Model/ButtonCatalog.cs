using System.Text.Json.Nodes;

namespace OpenBlood.Model;

// The button actions the app offers, mirrored from the Full Key Programming encoder or read
// from the service, and the keyboard keys a button can send. The same catalog as the macOS
// and Linux apps.
public sealed record ButtonCommand(string Id, string Label, string Category, string EditorLabel);

public sealed record ButtonInput(string Id, string Title);

public enum AssignmentKind
{
    Keyboard,
    Command,
    ProfileCycle,
    Unassigned,
    Stored,
}

// Modifiers holds KeyCodes.ModifierNames bits: Ctrl, Shift, Alt, and Windows.
public sealed record ButtonAssignment(AssignmentKind Kind, int Usage = 0, ButtonCommand? Command = null, string Stored = "", int Modifiers = 0)
{
    public static ButtonAssignment Keyboard(int usage, int modifiers = 0) =>
        new(AssignmentKind.Keyboard, usage, Modifiers: modifiers & KeyCodes.AllModifiers);

    public static ButtonAssignment FromCommand(ButtonCommand command) =>
        command == ButtonCatalog.NextProfile ? ProfileCycle : new(AssignmentKind.Command, Command: command);

    public static readonly ButtonAssignment ProfileCycle = new(AssignmentKind.ProfileCycle);
    public static readonly ButtonAssignment Unassigned = new(AssignmentKind.Unassigned);

    public static ButtonAssignment FromStored(string label) => new(AssignmentKind.Stored, Stored: label);

    public string Category => Kind switch
    {
        AssignmentKind.Keyboard => "keyboard",
        AssignmentKind.Command => Command!.Category,
        AssignmentKind.Unassigned => "none",
        _ => "mouse",
    };

    public string Label => Kind switch
    {
        AssignmentKind.Keyboard => KeyCodes.ShortcutLabel(Usage, Modifiers),
        AssignmentKind.Command => Command!.Label,
        AssignmentKind.ProfileCycle => "Next profile",
        AssignmentKind.Unassigned => "No action",
        _ => Stored,
    };

    // The `buttons.assign` action, or null for assignments the protocol cannot write.
    public JsonObject? WireAction()
    {
        switch (Kind)
        {
            case AssignmentKind.Unassigned:
                return new() { ["kind"] = "none" };
            case AssignmentKind.Keyboard when Modifiers == 0:
                return new() { ["kind"] = "keyboard", ["usage"] = Usage };
            case AssignmentKind.Keyboard:
                // A modifier key is assigned alone; the firmware has no combination of modifiers only.
                if (KeyCodes.IsModifier(Usage))
                {
                    return null;
                }
                return new()
                {
                    ["kind"] = "keyboard",
                    ["usage"] = Usage,
                    ["modifiers"] = new JsonArray(KeyCodes.ModifierList(Modifiers).Select(name => (JsonNode?)name).ToArray()),
                };
            case AssignmentKind.Command:
                var command = Command!;
                if (command.Category == "mouse" && command.Id.StartsWith("scroll-", StringComparison.Ordinal))
                {
                    return new() { ["kind"] = "scroll", ["name"] = command.Id[7..] };
                }
                if (ButtonCatalog.MouseClickPresets.Contains(command) || command.Category == "shortcuts")
                {
                    return new() { ["kind"] = "office", ["name"] = command.Id };
                }
                return command.Category switch
                {
                    "mouse" => new() { ["kind"] = "mouse", ["name"] = command.Id },
                    "sensitivity" => new() { ["kind"] = "cpi", ["name"] = command.Id },
                    "media" => new() { ["kind"] = "media", ["name"] = command.Id },
                    "sniper" => new() { ["kind"] = "sniper", ["preset"] = int.Parse(command.Id) },
                    _ => null,
                };
            default:
                return null;
        }
    }
}

public static class ButtonCatalog
{
    private static ButtonCommand[] Commands(string category, params (string Id, string Label)[] entries) =>
        entries.Select(entry => new ButtonCommand(entry.Id, entry.Label, category, entry.Label)).ToArray();

    private static readonly Dictionary<string, ButtonCommand[]> Catalog = new()
    {
        ["mouse"] = Commands("mouse", ("left", "Left click"), ("right", "Right click"), ("middle", "Middle click"), ("back", "Back"),
            ("forward", "Forward"), ("scroll-up", "Scroll up"), ("scroll-down", "Scroll down")),
        ["sensitivity"] =
        [
            new("up", "CPI Up", "sensitivity", "Next CPI preset"),
            new("down", "CPI Down", "sensitivity", "Previous CPI preset"),
            new("cycle", "Cycle CPI presets", "sensitivity", "Cycle CPI presets"),
        ],
        ["sniper"] = Commands("sniper", ("1", "Sniper Rifle 1"), ("2", "Sniper Rifle 2"), ("3", "Sniper Rifle 3"), ("4", "Sniper Rifle 4"),
            ("5", "Sniper Rifle 5"), ("6", "Sniper Rifle 6")),
    };

    // Click macros that the firmware stores with the office shortcuts.
    public static ButtonCommand[] MouseClickPresets { get; private set; } = [];

    // The Office Hot Keys and media actions from the service's buttons.catalog.
    private static ButtonCommand[] _shortcuts = [];
    private static ButtonCommand[] _media = [];

    public static void Load(JsonObject? catalog)
    {
        var office = (catalog?["office"] as JsonArray ?? []).OfType<JsonObject>()
            .Select(action => (Action: action, Mouse: action["menu"]?.GetValue<string>() == "mouse")).ToArray();
        ButtonCommand Command(JsonObject action, string category)
        {
            var label = action["label"]!.GetValue<string>();
            return new(action["name"]!.GetValue<string>(), label, category, label);
        }
        _shortcuts = office.Where(entry => !entry.Mouse).Select(entry => Command(entry.Action, "shortcuts")).ToArray();
        MouseClickPresets = office.Where(entry => entry.Mouse).Select(entry => Command(entry.Action, "mouse")).ToArray();
        _media = (catalog?["media"] as JsonArray ?? []).OfType<JsonObject>().Select(action => Command(action, "media")).ToArray();
    }

    // The firmware's button preset cycle, shown as switching to the next button profile.
    public static readonly ButtonCommand NextProfile = new("cycle-button-presets", "Next button profile", "mouse", "Next button profile");

    private static readonly string[] AllCategories = ["keyboard", "mouse", "sensitivity", "shortcuts", "media", "sniper", "none"];

    // Inputs in the order the device writes them.
    public static readonly ButtonInput[] Inputs =
    [
        new("left", "Left click"), new("right", "Right click"), new("middle", "Middle click"), new("back", "Back"),
        new("forward", "Forward"), new("scroll-up", "Scroll up"), new("scroll-down", "Scroll down"), new("1", "1"),
        new("n", "N"), new("3", "3"),
    ];

    public static ButtonCommand[] CommandsIn(string category) => category switch
    {
        "shortcuts" => _shortcuts,
        "media" => _media,
        _ => Catalog.GetValueOrDefault(category, []),
    };

    public static ButtonInput? Input(string id) => Inputs.FirstOrDefault(input => input.Id == id);

    // The inputs that can switch to the next button profile.
    public static bool CanCycleProfiles(string input) => input is "middle" or "back" or "forward" or "1" or "n" or "3";

    public static bool CanEditInput(string input, int profile) => input != "left" || profile != 1;

    public static ButtonAssignment DefaultAssignment(string input)
    {
        if (input == "1")
        {
            return ButtonAssignment.FromCommand(CommandsIn("sensitivity")[0]);
        }
        if (input == "n")
        {
            return ButtonAssignment.FromCommand(CommandsIn("sensitivity")[1]);
        }
        var command = CommandsIn("mouse").FirstOrDefault(command => command.Id == input);
        return command is null ? ButtonAssignment.Unassigned : ButtonAssignment.FromCommand(command);
    }

    public static string CategoryTitle(string category) => category switch
    {
        "keyboard" => "Keyboard",
        "mouse" => "Mouse",
        "sensitivity" => "Sensitivity",
        "shortcuts" => "Shortcuts",
        "media" => "Media",
        "sniper" => "Sniper presets",
        "none" => "No action",
        _ => category,
    };

    // Segoe Fluent Icons glyphs for the categories.
    public static string CategoryGlyph(string category) => category switch
    {
        "keyboard" => "",
        "mouse" => "",
        "sensitivity" => "",
        "shortcuts" => "",
        "media" => "",
        "sniper" => "",
        _ => "",
    };

    public static string[] InputCategories(string input) => input switch
    {
        "right" => ["keyboard", "mouse", "sniper", "none"],
        "middle" => ["keyboard", "mouse", "shortcuts", "media", "none"],
        "scroll-up" or "scroll-down" => ["keyboard", "mouse", "none"],
        "back" or "forward" => AllCategories,
        _ => AllCategories.Where(category => category != "sniper").ToArray(),
    };

    public static ButtonCommand[] CategoryCommands(string input, string category, bool allowsProfileCycle)
    {
        var result = CommandsIn(category).ToList();
        if (category == "mouse")
        {
            if (allowsProfileCycle && CanCycleProfiles(input))
            {
                result.Insert(0, NextProfile);
            }
            if (InputCategories(input).Contains("shortcuts"))
            {
                result.AddRange(MouseClickPresets);
            }
        }
        return result.ToArray();
    }

    public static ButtonCommand? SensitivityCommand(string? id) => CommandsIn("sensitivity").FirstOrDefault(command => command.Id == id);
}
