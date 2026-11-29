using System.Globalization;
using Microsoft.UI.Xaml;
using Microsoft.UI.Xaml.Automation;
using Microsoft.UI.Xaml.Controls;
using Microsoft.UI.Xaml.Input;
using Microsoft.UI.Xaml.Media;
using Microsoft.UI.Xaml.Shapes;
using OpenBlood.Model;
using Windows.System;
using Windows.UI;

namespace OpenBlood.Views;

// The lighting animation as three channel graphs over time. Palette mode edits the seven colors,
// one point per color in each graph; channel mode edits each channel's curve with handles.
public sealed partial class LightingEditorSheet : Sheet
{
    private const double SideWidth = 220;
    private static readonly string[] ChannelNames = ["Red", "Green", "Blue"];
    private static readonly string[] PaletteWaves = ["fade", "sine", "log", "steps", "sawtooth"];

    private sealed class ChannelFields
    {
        public required ComboBox Curve;
        public required FrameworkElement Component;
        public required NumberBox ComponentBox;
        public required TextBlock ComponentLabel;
        public required FrameworkElement Level;
        public required NumberBox LevelBox;
        public required TextBlock ConstantNote;
        public required FrameworkElement Cycle;
        public required NumberBox CycleBox;
        public required TextBlock CycleUnit;
        public required FrameworkElement Shift;
        public required NumberBox ShiftBox;
        public required FrameworkElement Range;
        public required NumberBox LowBox;
        public required NumberBox HighBox;
        public required LightingGraph Graph;
    }

    private readonly AnimationEditor _editor;
    private readonly LightingAnimation _original;
    private readonly string[] _curves;
    private readonly Button _use;
    private readonly TextBlock _hint = Text("", "CaptionTextBlockStyle", secondary: true);
    private readonly SegmentedChoice _mode = new() { Options = "Palette;Channels", HorizontalAlignment = HorizontalAlignment.Right };
    private readonly StackPanel _paletteSection = new() { Spacing = 10, Padding = new Thickness(10, 0, 10, 0) };
    private readonly TextBlock _colorLabel = Text("", "CaptionTextBlockStyle", secondary: true);
    private readonly TextBox _hex = new() { Width = 88, FontFamily = new FontFamily("Consolas") };
    private readonly Canvas _swatches = new() { Height = 46 };
    private readonly SegmentedChoice _wave = new() { Options = "Fade;Sine;Log;Steps;Sawtooth", HorizontalAlignment = HorizontalAlignment.Left };
    private readonly List<ChannelFields> _channels = [];
    private readonly Slider _speed = new() { Minimum = 1, Maximum = LightingAnimation.SpeedOrder.Length, StepFrequency = 1, Width = 220, VerticalAlignment = VerticalAlignment.Center };
    private readonly TextBlock _speedText = new() { VerticalAlignment = VerticalAlignment.Center, FontWeight = Microsoft.UI.Text.FontWeights.SemiBold };
    private bool _syncing;

    public LightingEditorSheet(LightingAnimation animation, string[] curves, int selectedColor, Action<LightingAnimation> onSave)
        : this(new AnimationEditor(animation.Clone(), selectedColor), animation, curves, onSave, new StackPanel { Spacing = 12, Width = 860 },
            new StackPanel { Orientation = Orientation.Horizontal, Spacing = 12 }, Plain("Cancel"), Accent("Use animation"))
    {
    }

    private LightingEditorSheet(AnimationEditor editor, LightingAnimation original, string[] curves, Action<LightingAnimation> onSave,
        StackPanel body, StackPanel speed, Button cancel, Button use) : base("Lighting animation", body, [speed], [cancel, use], maxWidth: 940)
    {
        _editor = editor;
        _original = original;
        _curves = curves;
        _use = use;
        cancel.Click += (_, _) => Close();
        use.Click += (_, _) =>
        {
            Close();
            onSave(_editor.Animation.Clone());
        };

        var header = new Grid { ColumnSpacing = 12, Margin = new Thickness(0, -8, 0, 0) };
        header.ColumnDefinitions.Add(new ColumnDefinition());
        header.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
        _hint.VerticalAlignment = VerticalAlignment.Center;
        header.Children.Add(_hint);
        Grid.SetColumn(_mode, 1);
        header.Children.Add(_mode);
        AutomationProperties.SetName(_mode, "Mode");
        _mode.SelectionChanged += (_, _) => Edit(() => _editor.Animation.Wave = _mode.SelectedIndex == 1 ? LightingAnimation.ChannelWave : LightingAnimation.Fade);
        body.Children.Add(header);

        BuildPalette();
        body.Children.Add(_paletteSection);
        for (var channel = 0; channel < 3; ++channel)
        {
            body.Children.Add(ChannelCard(channel));
        }

        var mixed = Row(SideWidth);
        mixed.Children.Add(new StackPanel
        {
            Spacing = 2,
            Children = { Text("Mixed color", "BodyStrongTextBlockStyle"), Text("Rear-centre LED", "CaptionTextBlockStyle", secondary: true) },
        });
        var strip = new LightingGraph(LightingGraph.GraphKind.Strip, _editor) { Height = 22, VerticalAlignment = VerticalAlignment.Center };
        Grid.SetColumn(strip, 1);
        mixed.Children.Add(strip);
        mixed.Padding = new Thickness(10, 0, 10, 0);
        body.Children.Add(mixed);

        // The speed sits in the footer, left of the buttons.
        AutomationProperties.SetName(_speed, "Speed");
        _speed.ValueChanged += (_, args) => Edit(() => _editor.Animation.SpeedPosition = (int)Math.Round(args.NewValue));
        speed.Children.Add(new TextBlock { Text = "Speed", VerticalAlignment = VerticalAlignment.Center });
        speed.Children.Add(_speed);
        speed.Children.Add(_speedText);

        _editor.Changed += Refresh;
        _swatches.SizeChanged += (_, _) => PlaceSwatches();
        Refresh();
    }

    private void Edit(Action change)
    {
        if (!_syncing)
        {
            _editor.Edit(change);
        }
    }

    private static Grid Row(double sideWidth)
    {
        var row = new Grid { ColumnSpacing = 12 };
        row.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(sideWidth) });
        row.ColumnDefinitions.Add(new ColumnDefinition());
        return row;
    }

    private void BuildPalette()
    {
        var colors = Row(SideWidth);
        _colorLabel.VerticalAlignment = VerticalAlignment.Center;
        AutomationProperties.SetName(_hex, "Color hex");
        _hex.LostFocus += (_, _) => CommitHex();
        _hex.KeyDown += (_, args) =>
        {
            if (args.Key == VirtualKey.Enter)
            {
                args.Handled = true;
                CommitHex();
            }
        };
        colors.Children.Add(new StackPanel
        {
            Spacing = 6,
            Children =
            {
                Text("Colors", "BodyStrongTextBlockStyle"),
                new StackPanel { Orientation = Orientation.Horizontal, Spacing = 8, Children = { _colorLabel, _hex } },
            },
        });
        for (var index = 0; index < 7; ++index)
        {
            var color = index;
            var swatch = new Button
            {
                Width = 36,
                Padding = new Thickness(0),
                Background = new SolidColorBrush(Microsoft.UI.Colors.Transparent),
                BorderThickness = new Thickness(0),
                Content = new StackPanel
                {
                    Spacing = 3,
                    Children =
                    {
                        new Border { Width = 34, Height = 24, CornerRadius = new CornerRadius(6) },
                        new TextBlock { FontSize = 11, HorizontalAlignment = HorizontalAlignment.Center },
                    },
                },
            };
            AutomationProperties.SetName(swatch, $"Color {index + 1}");
            swatch.Click += (_, _) => _editor.Edit(() => _editor.SelectedColor = color);
            _swatches.Children.Add(swatch);
        }
        Grid.SetColumn(_swatches, 1);
        colors.Children.Add(_swatches);
        _paletteSection.Children.Add(colors);

        var between = Row(SideWidth);
        between.Children.Add(new TextBlock { Text = "Between colors", VerticalAlignment = VerticalAlignment.Center });
        AutomationProperties.SetName(_wave, "Between colors");
        _wave.SelectionChanged += (_, _) => Edit(() => _editor.Animation.Wave = PaletteWaves[_wave.SelectedIndex]);
        Grid.SetColumn(_wave, 1);
        between.Children.Add(_wave);
        _paletteSection.Children.Add(between);
    }

    private void PlaceSwatches()
    {
        var step = (_swatches.ActualWidth - LightingGraph.PlotLeading - LightingGraph.PlotTrailing) / 7;
        for (var index = 0; index < _swatches.Children.Count; ++index)
        {
            Canvas.SetLeft(_swatches.Children[index], LightingGraph.PlotLeading + step * index - 18);
        }
    }

    private void CommitHex()
    {
        var hex = _hex.Text.Trim().TrimStart('#').ToLowerInvariant();
        if (hex.Length == 6 && int.TryParse(hex, NumberStyles.HexNumber, CultureInfo.InvariantCulture, out _))
        {
            Edit(() => _editor.Animation.Palette[_editor.SelectedColor] = hex);
        }
        else
        {
            Refresh();
        }
    }

    // The accessible name says the channel, since every card has the same fields.
    private static NumberBox Number(string name, double small = 1, bool spin = true)
    {
        var box = new NumberBox
        {
            Width = spin ? 116 : 64,
            SmallChange = small,
            LargeChange = small * 10,
            SpinButtonPlacementMode = spin ? NumberBoxSpinButtonPlacementMode.Inline : NumberBoxSpinButtonPlacementMode.Hidden,
            ValidationMode = NumberBoxValidationMode.InvalidInputOverwritten,
        };
        AutomationProperties.SetName(box, name);
        return box;
    }

    private static StackPanel Field(string label, FrameworkElement box, TextBlock? unit = null, TextBlock? labelBlock = null)
    {
        var title = labelBlock ?? new TextBlock();
        title.Text = label;
        title.Width = 48;
        title.VerticalAlignment = VerticalAlignment.Center;
        title.Style = Resource<Style>("CaptionTextBlockStyle");
        title.Foreground = Resource<Brush>("TextFillColorSecondaryBrush");
        var panel = new StackPanel { Orientation = Orientation.Horizontal, Spacing = 6, Children = { title, box } };
        if (unit is not null)
        {
            unit.VerticalAlignment = VerticalAlignment.Center;
            unit.Style = Resource<Style>("CaptionTextBlockStyle");
            unit.Foreground = Resource<Brush>("TextFillColorSecondaryBrush");
            panel.Children.Add(unit);
        }
        return panel;
    }

    private Border ChannelCard(int channel)
    {
        var name = ChannelNames[channel];
        var curve = new ComboBox { Width = 112, VerticalAlignment = VerticalAlignment.Center };
        foreach (var option in _curves)
        {
            curve.Items.Add(Capitalized(option));
        }
        AutomationProperties.SetName(curve, $"{name} curve");
        curve.SelectionChanged += (_, _) =>
        {
            if (curve.SelectedIndex >= 0)
            {
                Edit(() => Update(channel, settings => settings with { Curve = _curves[curve.SelectedIndex] }));
            }
        };

        var componentLabel = new TextBlock();
        var componentBox = Number($"{name} value");
        componentBox.Minimum = 0;
        componentBox.Maximum = 255;
        componentBox.ValueChanged += (_, args) => EditNumber(args.NewValue, value =>
            _editor.Animation.SetComponent(_editor.SelectedColor, channel, (int)Math.Round(value)));

        var levelBox = Number($"{name} level");
        levelBox.Minimum = 0;
        levelBox.Maximum = 255;
        levelBox.ValueChanged += (_, args) => EditNumber(args.NewValue, value =>
            Update(channel, settings => settings with { High = (int)Math.Round(value), Low = (int)Math.Round(value) }));

        var cycleUnit = new TextBlock();
        var cycleBox = Number($"{name} cycle", 0.1);
        cycleBox.Minimum = 0;
        cycleBox.ValueChanged += (_, args) => EditNumber(args.NewValue, breaths =>
            Update(channel, settings => settings with { Speed = breaths <= 0 ? 0 : Math.Clamp((int)Math.Round(128 / breaths), 1, 255) }));

        var shiftBox = Number($"{name} shift", 15);
        shiftBox.ValueChanged += (_, args) => EditNumber(args.NewValue, degrees =>
        {
            var wrapped = ((int)Math.Round(degrees) % 360 + 360) % 360;
            Update(channel, settings => settings with { Phase = (int)Math.Round(wrapped * 256.0 / 360) & 255 });
        });

        var lowBox = Number($"{name} low", spin: false);
        var highBox = Number($"{name} high", spin: false);
        foreach (var box in new[] { lowBox, highBox })
        {
            box.Minimum = 0;
            box.Maximum = 255;
        }
        lowBox.ValueChanged += (_, args) => EditNumber(args.NewValue, value => Update(channel, settings => settings with { Low = (int)Math.Round(value) }));
        highBox.ValueChanged += (_, args) => EditNumber(args.NewValue, value => Update(channel, settings => settings with { High = (int)Math.Round(value) }));

        var graph = new LightingGraph(LightingGraph.GraphKind.Graph, _editor, channel);
        AutomationProperties.SetName(graph, $"{name} over time");
        var fields = new ChannelFields
        {
            Curve = curve,
            Component = Field("Color", componentBox, labelBlock: componentLabel),
            ComponentBox = componentBox,
            ComponentLabel = componentLabel,
            Level = Field("Level", levelBox),
            LevelBox = levelBox,
            ConstantNote = Text("A constant channel has no cycle.", "CaptionTextBlockStyle", secondary: true),
            Cycle = Field("Cycle", cycleBox, cycleUnit),
            CycleBox = cycleBox,
            CycleUnit = cycleUnit,
            Shift = Field("Shift", shiftBox, new TextBlock { Text = "°" }),
            ShiftBox = shiftBox,
            Range = Field("Range", new StackPanel
            {
                Orientation = Orientation.Horizontal,
                Spacing = 6,
                Children = { lowBox, new TextBlock { Text = "–", VerticalAlignment = VerticalAlignment.Center }, highBox },
            }),
            LowBox = lowBox,
            HighBox = highBox,
            Graph = graph,
        };
        _channels.Add(fields);

        var title = new Grid { ColumnSpacing = 8 };
        title.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
        title.ColumnDefinitions.Add(new ColumnDefinition());
        title.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
        title.Children.Add(new Ellipse { Width = 9, Height = 9, Fill = new SolidColorBrush(LightingGraph.ChannelColors[channel]), VerticalAlignment = VerticalAlignment.Center });
        var label = Text(name, "BodyStrongTextBlockStyle");
        label.VerticalAlignment = VerticalAlignment.Center;
        Grid.SetColumn(label, 1);
        title.Children.Add(label);
        Grid.SetColumn(curve, 2);
        title.Children.Add(curve);

        var side = new StackPanel
        {
            Spacing = 6,
            Children = { title, fields.Component, fields.Level, fields.ConstantNote, fields.Cycle, fields.Shift, fields.Range },
        };
        var row = Row(SideWidth);
        row.Children.Add(side);
        Grid.SetColumn(graph, 1);
        row.Children.Add(graph);
        return new Border
        {
            Child = row,
            Padding = new Thickness(10),
            CornerRadius = new CornerRadius(8),
            Background = new SolidColorBrush(Color.FromArgb(255, 0x10, 0x10, 0x12)),
            BorderBrush = Resource<Brush>("CardStrokeColorDefaultBrush"),
            BorderThickness = new Thickness(1),
        };
    }

    private void Update(int channel, Func<LightingChannel, LightingChannel> change) =>
        _editor.Animation.Channels[channel] = change(_editor.Animation.Channels[channel]);

    private void EditNumber(double value, Action<double> change)
    {
        if (!double.IsNaN(value))
        {
            Edit(() => change(value));
        }
    }

    private static string Capitalized(string text) => text.Length == 0 ? text : char.ToUpperInvariant(text[0]) + text[1..];

    private void Refresh()
    {
        _syncing = true;
        try
        {
            var animation = _editor.Animation;
            var channels = animation.UsesChannels;
            var selected = _editor.SelectedColor;
            _hint.Text = channels
                ? "Drag ○ to set the range and cycle length, ◆ to shift a curve in time."
                : "Drag a point to change one channel of a color, or click a color to select it.";
            _mode.SelectedIndex = channels ? 1 : 0;
            _paletteSection.Visibility = channels ? Visibility.Collapsed : Visibility.Visible;
            _colorLabel.Text = $"Color {selected + 1}";
            if (_hex.XamlRoot is null || !ReferenceEquals(FocusManager.GetFocusedElement(_hex.XamlRoot), _hex))
            {
                _hex.Text = animation.Palette[selected].ToUpperInvariant();
            }
            _wave.SelectedIndex = Array.IndexOf(PaletteWaves, animation.Wave);
            for (var index = 0; index < _swatches.Children.Count; ++index)
            {
                var content = (StackPanel)((Button)_swatches.Children[index]).Content;
                var swatch = (Border)content.Children[0];
                var number = (TextBlock)content.Children[1];
                var rgb = LightingAnimation.Rgb(animation.Palette[index]);
                swatch.Background = new SolidColorBrush(Color.FromArgb(255, (byte)(rgb >> 16), (byte)(rgb >> 8), (byte)rgb));
                swatch.BorderBrush = new SolidColorBrush(index == selected ? Microsoft.UI.Colors.White : Color.FromArgb(64, 255, 255, 255));
                swatch.BorderThickness = new Thickness(index == selected ? 2 : 1);
                number.Text = $"{index + 1}";
                number.FontWeight = index == selected ? Microsoft.UI.Text.FontWeights.Bold : Microsoft.UI.Text.FontWeights.Normal;
            }

            for (var channel = 0; channel < 3; ++channel)
            {
                var fields = _channels[channel];
                var settings = animation.Channels[channel];
                var constant = settings.Curve == "constant";
                static Visibility Shown(bool shown) => shown ? Visibility.Visible : Visibility.Collapsed;
                fields.Curve.Visibility = Shown(channels);
                fields.Curve.SelectedIndex = Array.IndexOf(_curves, settings.Curve);
                fields.Component.Visibility = Shown(!channels);
                fields.ComponentLabel.Text = $"Color {selected + 1}";
                fields.ComponentBox.Value = animation.Component(selected, channel);
                fields.Level.Visibility = Shown(channels && constant);
                fields.ConstantNote.Visibility = Shown(channels && constant);
                fields.LevelBox.Value = settings.High;
                fields.Cycle.Visibility = Shown(channels && !constant);
                fields.Shift.Visibility = Shown(channels && !constant);
                fields.Range.Visibility = Shown(channels && !constant);
                fields.CycleBox.Value = settings.Speed == 0 ? 0 : Math.Round(settings.CycleBreaths, 1);
                fields.CycleUnit.Text = settings.Speed == 0 ? "still" : "breaths";
                fields.ShiftBox.Value = Math.Round(settings.Phase * 360.0 / 256);
                fields.LowBox.Value = settings.Low;
                fields.HighBox.Value = settings.High;
                fields.Graph.Height = channels ? 118 : 104;
            }
            _speed.Value = animation.SpeedPosition;
            _speedText.Text = $"{animation.SpeedPosition} of {LightingAnimation.SpeedOrder.Length}";
            _use.IsEnabled = !animation.Equals(_original);
        }
        finally
        {
            _syncing = false;
        }
    }
}
