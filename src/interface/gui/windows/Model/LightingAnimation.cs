using System.Globalization;
using System.Text.Json.Nodes;

namespace OpenBlood.Model;

// One color channel of a channel-mode animation. Speed is added to a 16-bit phase per breathing
// step: one cycle takes 128 / speed breaths, and 0 holds still.
public readonly record struct LightingChannel(int Speed, string Curve, int Phase, int Low, int High)
{
    public bool Moves => Speed > 0 && Curve != "constant";
    public double CycleBreaths => 128.0 / Math.Max(Speed, 1);
}

// A smooth-palette lighting animation as lighting.setAnimation takes it, and its red, green, and
// blue values over time, measured in breaths at the selected speed. The math matches the macOS
// app's LightingAnimation.swift.
public sealed class LightingAnimation : IEquatable<LightingAnimation>
{
    public const string ChannelWave = "channels";
    public const string Fade = "fade";
    // Firmware speed settings from slowest to fastest, with breathing increments 1, 2, 3, 4, 6, 8, 11, and 15.
    public static readonly int[] SpeedOrder = [1, 0, 2, 3, 4, 5, 6, 7];

    public string Wave { get; set; } = Fade;
    // The firmware's speed setting: 0 is the stock speed, between settings 1 and 2.
    public int Speed { get; set; }
    public string[] Palette { get; set; } = [];
    public LightingChannel[] Channels { get; set; } = [new(0, "triangle", 0, 0, 0), new(0, "triangle", 0, 0, 0), new(0, "triangle", 0, 0, 0)];

    public bool UsesChannels => Wave == ChannelWave;

    public LightingAnimation Clone() => new() { Wave = Wave, Speed = Speed, Palette = (string[])Palette.Clone(), Channels = (LightingChannel[])Channels.Clone() };

    public static LightingAnimation? FromJson(JsonNode? node)
    {
        if (node is not JsonObject { } json || json["wave"]?.GetValue<string>() is not { } wave ||
            json["palette"] is not JsonArray { Count: 7 } palette || json["channels"] is not JsonArray { Count: 3 } channels)
        {
            return null;
        }
        return new LightingAnimation
        {
            Wave = wave,
            Speed = json["speed"]?.GetValue<int>() ?? 0,
            Palette = palette.Select(color => color!.GetValue<string>()).ToArray(),
            Channels = channels.Select(channel => new LightingChannel(
                channel!["speed"]?.GetValue<int>() ?? 0, channel["curve"]?.GetValue<string>() ?? "triangle",
                channel["phase"]?.GetValue<int>() ?? 0, channel["low"]?.GetValue<int>() ?? 0, channel["high"]?.GetValue<int>() ?? 0)).ToArray(),
        };
    }

    public JsonObject ToJson() => new()
    {
        ["wave"] = Wave,
        ["speed"] = Speed,
        ["palette"] = new JsonArray(Palette.Select(color => (JsonNode?)color).ToArray()),
        ["channels"] = new JsonArray(Channels.Select(channel => (JsonNode?)new JsonObject
        {
            ["speed"] = channel.Speed,
            ["curve"] = channel.Curve,
            ["phase"] = channel.Phase,
            ["low"] = channel.Low,
            ["high"] = channel.High,
        }).ToArray()),
    };

    // The saved animation from lighting.get, when the firmware has the smooth-palette patch.
    // Channel mode stores its settings over the palette, and a palette animation has no
    // channels, so the missing half comes from the first preset that has it.
    public static LightingAnimation? Saved(JsonObject lighting, IReadOnlyList<LightingPreset> presets)
    {
        if (lighting["smoothPalettePatch"]?.GetValue<bool>() != true || lighting["savedWave"] is not JsonValue savedWave ||
            !savedWave.TryGetValue<string>(out var wave))
        {
            return null;
        }
        var palette = wave == ChannelWave
            ? presets.FirstOrDefault(preset => !preset.Animation.UsesChannels)?.Animation.ToJson()["palette"]
            : lighting["savedPalette"]?.DeepClone();
        var channels = lighting["savedChannels"] is JsonArray saved
            ? saved.DeepClone()
            : presets.FirstOrDefault(preset => preset.Animation.UsesChannels)?.Animation.ToJson()["channels"];
        return FromJson(new JsonObject
        {
            ["wave"] = wave,
            ["speed"] = lighting["savedSpeed"]?.GetValue<int>() ?? 0,
            ["palette"] = palette?.DeepClone(),
            ["channels"] = channels?.DeepClone(),
        });
    }

    // Whether two animations look the same on the mouse.
    public bool Shows(LightingAnimation other) =>
        Wave == other.Wave && Speed == other.Speed &&
        (UsesChannels ? Channels.SequenceEqual(other.Channels) : Palette.SequenceEqual(other.Palette));

    // Takes the wave, the speed, and the half of the animation that a preset uses.
    public void Use(LightingAnimation preset)
    {
        Wave = preset.Wave;
        Speed = preset.Speed;
        if (preset.UsesChannels)
        {
            Channels = (LightingChannel[])preset.Channels.Clone();
        }
        else
        {
            Palette = (string[])preset.Palette.Clone();
        }
    }

    // The speed setting as a position from 1 (slowest) to 8.
    public int SpeedPosition
    {
        get => Array.IndexOf(SpeedOrder, Speed) is var index and >= 0 ? index + 1 : 2;
        set => Speed = SpeedOrder[Math.Clamp(value, 1, SpeedOrder.Length) - 1];
    }

    // The graph's time window: the palette's seven breaths, or whole breaths that show one cycle
    // of the slowest moving channel, 4 to 16 of them.
    public double Span
    {
        get
        {
            if (!UsesChannels)
            {
                return Palette.Length;
            }
            var longest = Channels.Where(channel => channel.Moves).Select(channel => channel.CycleBreaths).DefaultIfEmpty(4).Max();
            return Math.Min(16, Math.Max(4, Math.Ceiling(longest)));
        }
    }

    public static double Shape(string curve, double phase)
    {
        var p = phase - Math.Floor(phase);
        var triangle = 1 - Math.Abs(2 * p - 1);
        return curve switch
        {
            "triangle" => triangle,
            "sine" => (1 - Math.Cos(2 * Math.PI * p)) / 2,
            "log" => Math.Log(1 + 63 * triangle) / Math.Log(64),
            "steps" => Math.Min(3, Math.Floor(4 * triangle)) / 3,
            "sawtooth" => p,
            _ => 1,
        };
    }

    public static int Rgb(string hex) => int.TryParse(hex, NumberStyles.HexNumber, CultureInfo.InvariantCulture, out var rgb) ? rgb : 0;

    public double Component(int color, int channel) =>
        color >= 0 && color < Palette.Length ? (Rgb(Palette[color]) >> (16 - 8 * channel)) & 255 : 0;

    public void SetComponent(int color, int channel, int value)
    {
        if (color < 0 || color >= Palette.Length || channel is < 0 or > 2)
        {
            return;
        }
        var shift = 16 - 8 * channel;
        var rgb = Rgb(Palette[color]) & ~(255 << shift) | Math.Clamp(value, 0, 255) << shift;
        Palette[color] = rgb.ToString("x6", CultureInfo.InvariantCulture);
    }

    // A channel's value 0-255 at a time in breaths.
    public double Value(int channel, double time)
    {
        if (!UsesChannels)
        {
            if (Palette.Length == 0)
            {
                return 0;
            }
            var color = (int)Math.Floor(time) % Palette.Length;
            var t = time - Math.Floor(time);
            var current = Component(color, channel);
            return Wave == Fade
                ? current + (Component((color + 1) % Palette.Length, channel) - current) * t
                : current * Shape(Wave, t);
        }
        var settings = Channels[channel];
        if (settings.Curve == "constant")
        {
            return settings.High;
        }
        var phase = time * settings.Speed / 128 + settings.Phase / 256.0;
        return settings.Low + (settings.High - settings.Low) * Shape(settings.Curve, phase);
    }

    // The first peak of a channel, where its shift handle sits.
    public double Peak(int channel)
    {
        var settings = Channels[channel];
        if (settings.Speed <= 0)
        {
            return 0;
        }
        var time = (PeakPhase(settings) - settings.Phase / 256.0) * settings.CycleBreaths;
        while (time < 0)
        {
            time += settings.CycleBreaths;
        }
        return time;
    }

    public static double PeakPhase(LightingChannel channel) => channel.Curve == "sawtooth" ? 0.999 : 0.5;

    public bool Equals(LightingAnimation? other) =>
        other is not null && Wave == other.Wave && Speed == other.Speed &&
        Palette.SequenceEqual(other.Palette) && Channels.SequenceEqual(other.Channels);

    public override bool Equals(object? obj) => Equals(obj as LightingAnimation);

    public override int GetHashCode() => HashCode.Combine(Wave, Speed);
}

public sealed record LightingPreset(string Id, string Label, LightingAnimation Animation);
