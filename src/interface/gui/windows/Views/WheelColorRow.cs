using System.Globalization;
using System.Runtime.InteropServices.WindowsRuntime;
using Microsoft.UI;
using Microsoft.UI.Xaml;
using Microsoft.UI.Xaml.Automation;
using Microsoft.UI.Xaml.Controls;
using Microsoft.UI.Xaml.Controls.Primitives;
using Microsoft.UI.Xaml.Input;
using Microsoft.UI.Xaml.Media;
using Microsoft.UI.Xaml.Media.Imaging;
using Microsoft.UI.Xaml.Shapes;
using OpenBlood.Model;
using Windows.UI;

namespace OpenBlood.Views;

// The wheel colors of the Lighting card. Left Click Programming shows one color per click mode
// of the 1, N, and 3 buttons; Full Key Programming always shows slot 1.
public sealed class WheelColorRow : StackPanel
{
    private static readonly string[] Buttons = ["1", "N", "3"];
    private readonly Func<DeviceSettings?> _settings;
    private readonly List<(Button Button, Ellipse Dot, TextBlock Hex)> _swatches = [];
    private bool _clickMode;

    public WheelColorRow(Func<DeviceSettings?> settings)
    {
        _settings = settings;
        Orientation = Orientation.Horizontal;
        Spacing = 6;
        VerticalAlignment = VerticalAlignment.Center;
    }

    public void Update(IReadOnlyList<string> colors, bool clickMode, bool enabled)
    {
        var count = clickMode ? 3 : 1;
        if (_swatches.Count != count || _clickMode != clickMode)
        {
            _clickMode = clickMode;
            Children.Clear();
            _swatches.Clear();
            for (var slot = 0; slot < count; ++slot)
            {
                AddSwatch(slot);
            }
        }
        for (var slot = 0; slot < count; ++slot)
        {
            var (button, dot, hex) = _swatches[slot];
            dot.Fill = new SolidColorBrush(WheelColor.Parse(colors[slot]));
            hex.Text = colors[slot].ToUpperInvariant();
            button.IsEnabled = enabled;
        }
    }

    // A slot's picker framed like its flyout, with the swatch it opens from, for the sample screens:
    // a window snapshot leaves out flyouts, which are popups of their own.
    public (FrameworkElement Picker, FrameworkElement Anchor)? Sample(int slot)
    {
        var index = _clickMode ? slot : 0;
        if (index < 0 || index >= _swatches.Count)
        {
            return null;
        }
        var picker = new WheelColorPicker(_clickMode ? $"Wheel · Click mode {Buttons[index]}" : "Wheel", index, _settings);
        picker.Load();
        var frame = new Border
        {
            Child = picker,
            Padding = new Thickness(16),
            CornerRadius = new CornerRadius(8),
            Background = Sheet.Resource<Brush>("SolidBackgroundFillColorTertiaryBrush"),
            BorderBrush = Sheet.Resource<Brush>("SurfaceStrokeColorFlyoutBrush"),
            BorderThickness = new Thickness(1),
        };
        return (frame, _swatches[index].Button);
    }

    private void AddSwatch(int slot)
    {
        var dot = new Ellipse { Width = 13, Height = 13, Stroke = new SolidColorBrush(Color.FromArgb(77, 255, 255, 255)), StrokeThickness = 1, VerticalAlignment = VerticalAlignment.Center };
        var hex = new TextBlock { FontFamily = new FontFamily("Consolas"), FontSize = 12, VerticalAlignment = VerticalAlignment.Center, Foreground = Sheet.Resource<Brush>("TextFillColorSecondaryBrush") };
        var content = new StackPanel { Orientation = Orientation.Horizontal, Spacing = 7, Children = { dot } };
        if (_clickMode)
        {
            content.Children.Add(new TextBlock { Text = Buttons[slot], FontWeight = Microsoft.UI.Text.FontWeights.SemiBold, VerticalAlignment = VerticalAlignment.Center });
        }
        content.Children.Add(hex);
        var title = _clickMode ? $"Wheel · Click mode {Buttons[slot]}" : "Wheel";
        var picker = new WheelColorPicker(title, slot, _settings);
        var flyout = new Flyout { Content = picker, Placement = FlyoutPlacementMode.Top };
        flyout.Opening += (_, _) => picker.Load();
        flyout.Closed += (_, _) => picker.Commit();
        var button = new Button { Content = content, Flyout = flyout, Padding = new Thickness(9, 3, 9, 3) };
        AutomationProperties.SetName(button, _clickMode ? $"Wheel color in click mode {Buttons[slot]}" : "Wheel color");
        Children.Add(button);
        _swatches.Add((button, dot, hex));
    }
}

public static class WheelColor
{
    public static readonly string[] Stock = ["ff0000", "00ff00", "ffff00"];
    public static readonly (string Name, string Hex)[] Presets =
        [("Red", "ff0000"), ("Orange", "ff4000"), ("Amber", "ff9000"), ("Yellow", "ffff00"), ("Lime", "90ff00"), ("Green", "00ff00")];

    public static Color Parse(string hex) => Color.FromArgb(255, Channel(hex, 0), Channel(hex, 2), 0);

    public static byte Channel(string hex, int offset) =>
        hex.Length >= offset + 2 && byte.TryParse(hex.AsSpan(offset, 2), NumberStyles.HexNumber, CultureInfo.InvariantCulture, out var value) ? value : (byte)0;

    public static string Hex(double red, double green) =>
        $"{(int)Math.Round(Math.Clamp(red, 0, 255)):x2}{(int)Math.Round(Math.Clamp(green, 0, 255)):x2}00";
}

// A red × green square with sliders, fields, and presets. The LED has no blue. Green grows to the
// right, along the longer side, since the eye tells green shades apart best, and red upwards. During a drag the
// controls follow once per rendered frame: a pointer event only records the latest color, so a burst
// of events, such as those that queue while the first update loads the control templates, costs one
// update. The settings take the color when the drag ends.
public sealed class WheelColorPicker : StackPanel
{
    private const double PadWidth = 296;
    private const double PadHeight = 168;
    private static WriteableBitmap? s_square;

    private readonly int _slot;
    private readonly Func<DeviceSettings?> _settings;
    // Wrapping hides the clear button, which a focused single-line box draws over its last characters.
    private readonly TextBox _hex = new() { Width = 80, FontFamily = new FontFamily("Consolas"), TextWrapping = TextWrapping.Wrap };
    private readonly SolidColorBrush _thumbFill = new(Colors.Black);
    private readonly Ellipse _thumb = new() { Width = 18, Height = 18, Stroke = new SolidColorBrush(Colors.White), StrokeThickness = 2.5, IsHitTestVisible = false };
    private readonly Slider _redSlider = Channel("Red", Color.FromArgb(255, 0xFF, 0x3B, 0x30));
    private readonly Slider _greenSlider = Channel("Green", Color.FromArgb(255, 0x34, 0xC7, 0x59));
    private readonly TextBox _redText = new() { Width = 56, TextAlignment = TextAlignment.Right, TextWrapping = TextWrapping.Wrap };
    private readonly TextBox _greenText = new() { Width = 56, TextAlignment = TextAlignment.Right, TextWrapping = TextWrapping.Wrap };
    private readonly Button _stock = new() { Content = "Stock" };
    private double _red;
    private double _green;
    private string _committed = "000000";
    private bool _syncing;
    private bool _frameRequested;

    public WheelColorPicker(string title, int slot, Func<DeviceSettings?> settings)
    {
        _slot = slot;
        _settings = settings;
        Width = 296;
        Spacing = 12;

        var header = new Grid { ColumnSpacing = 8 };
        header.ColumnDefinitions.Add(new ColumnDefinition());
        header.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
        header.Children.Add(new TextBlock { Text = title, Style = Sheet.Resource<Style>("BodyStrongTextBlockStyle"), VerticalAlignment = VerticalAlignment.Center });
        Grid.SetColumn(_hex, 1);
        header.Children.Add(_hex);
        AutomationProperties.SetName(_hex, "Wheel color as RRGG00");
        _hex.KeyDown += (_, args) => { if (args.Key == Windows.System.VirtualKey.Enter) ApplyHex(); };
        _hex.LostFocus += (_, _) => ApplyHex();
        Children.Add(header);

        // The square fills the picker's width; the thumb sits above it unclipped, so it shows whole at the edges.
        _thumb.Fill = _thumbFill;
        var thumbLayer = new Canvas { IsHitTestVisible = false, Children = { _thumb } };
        var pad = new Grid
        {
            Width = PadWidth, Height = PadHeight,
            Children =
            {
                new Border
                {
                    CornerRadius = new CornerRadius(8),
                    Background = new ImageBrush { ImageSource = Square(), Stretch = Stretch.Fill },
                    BorderBrush = new SolidColorBrush(Color.FromArgb(31, 255, 255, 255)),
                    BorderThickness = new Thickness(1),
                },
                thumbLayer,
            },
        };
        AutomationProperties.SetName(pad, "Wheel color");
        pad.PointerPressed += (_, args) => { pad.CapturePointer(args.Pointer); Pick(args.GetCurrentPoint(pad).Position); };
        pad.PointerMoved += (_, args) => { if (args.Pointer.IsInContact) Pick(args.GetCurrentPoint(pad).Position); };
        pad.PointerReleased += (_, args) => { pad.ReleasePointerCapture(args.Pointer); Commit(); };
        pad.PointerCaptureLost += (_, _) => Commit();
        Children.Add(pad);

        Children.Add(ChannelRow("Red", _redSlider, _redText, value => _red = value));
        Children.Add(ChannelRow("Green", _greenSlider, _greenText, value => _green = value));

        var presets = new StackPanel { Orientation = Orientation.Horizontal, Spacing = 8 };
        foreach (var (name, hex) in WheelColor.Presets)
        {
            var preset = new Button
            {
                Width = 20, Height = 20, MinWidth = 0, Padding = new Thickness(0), CornerRadius = new CornerRadius(10),
                Background = new SolidColorBrush(WheelColor.Parse(hex)), BorderBrush = new SolidColorBrush(Color.FromArgb(51, 255, 255, 255)),
            };
            ToolTipService.SetToolTip(preset, name);
            AutomationProperties.SetName(preset, name);
            preset.Click += (_, _) => Set(hex);
            presets.Children.Add(preset);
        }
        var footer = new Grid();
        footer.ColumnDefinitions.Add(new ColumnDefinition());
        footer.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
        footer.Children.Add(presets);
        Grid.SetColumn(_stock, 1);
        footer.Children.Add(_stock);
        ToolTipService.SetToolTip(_stock, $"The color the stock firmware shows: {WheelColor.Stock[slot].ToUpperInvariant()}");
        _stock.Click += (_, _) => Set(WheelColor.Stock[_slot]);
        Children.Add(footer);

        Children.Add(Sheet.Text("The wheel has red and green LEDs only. Brightness dims it with the rest of the mouse.", "CaptionTextBlockStyle", secondary: true));
    }

    // Takes the saved color when the flyout opens.
    public void Load()
    {
        _committed = _settings()?.WheelColors is { } colors && _slot < colors.Count ? colors[_slot] : WheelColor.Stock[_slot];
        _red = WheelColor.Channel(_committed, 0);
        _green = WheelColor.Channel(_committed, 2);
        Show();
    }

    public void Commit()
    {
        var hex = WheelColor.Hex(_red, _green);
        if (hex != _committed)
        {
            _committed = hex;
            _settings()?.SetWheelColor(_slot, hex);
        }
        Show();
    }

    private void Set(string hex)
    {
        _red = WheelColor.Channel(hex, 0);
        _green = WheelColor.Channel(hex, 2);
        Commit();
    }

    private void Pick(Windows.Foundation.Point point)
    {
        _green = Math.Round(Math.Clamp(point.X / PadWidth, 0, 1) * 255);
        _red = Math.Round((1 - Math.Clamp(point.Y / PadHeight, 0, 1)) * 255);
        RequestFrame();
    }

    private void RequestFrame()
    {
        if (!_frameRequested)
        {
            _frameRequested = true;
            CompositionTarget.Rendering += OnRendering;
        }
    }

    private void OnRendering(object? sender, object args)
    {
        CompositionTarget.Rendering -= OnRendering;
        _frameRequested = false;
        Show();
    }

    private void MoveThumb()
    {
        Canvas.SetLeft(_thumb, _green / 255 * PadWidth - _thumb.Width / 2);
        Canvas.SetTop(_thumb, (1 - _red / 255) * PadHeight - _thumb.Height / 2);
        _thumbFill.Color = WheelColor.Parse(WheelColor.Hex(_red, _green));
    }

    private void ApplyHex()
    {
        var text = _hex.Text.Trim().TrimStart('#').ToLowerInvariant();
        if (text.Length == 4) text += "00";
        // Losing focus with the text unchanged leaves a drag in progress alone.
        if (text == WheelColor.Hex(_red, _green)) return;
        if (text.Length == 6 && text.EndsWith("00", StringComparison.Ordinal) && text.All(Uri.IsHexDigit))
        {
            Set(text);
        }
        Show();
    }

    private void Show()
    {
        _syncing = true;
        var hex = WheelColor.Hex(_red, _green);
        _hex.Text = hex.ToUpperInvariant();
        MoveThumb();
        _redSlider.Value = _red;
        _greenSlider.Value = _green;
        _redText.Text = Math.Round(_red).ToString(CultureInfo.CurrentCulture);
        _greenText.Text = Math.Round(_green).ToString(CultureInfo.CurrentCulture);
        _stock.IsEnabled = hex != WheelColor.Stock[_slot];
        _syncing = false;
    }

    private static Slider Channel(string name, Color tint)
    {
        var slider = new Slider { Minimum = 0, Maximum = 255, StepFrequency = 1, VerticalAlignment = VerticalAlignment.Center };
        // The filled part takes the channel's color in every state, as on macOS.
        var fill = new SolidColorBrush(tint);
        foreach (var key in new[] { "SliderTrackValueFill", "SliderTrackValueFillPointerOver", "SliderTrackValueFillPressed" })
        {
            slider.Resources[key] = fill;
        }
        AutomationProperties.SetName(slider, name);
        return slider;
    }

    private Grid ChannelRow(string name, Slider slider, TextBox field, Action<double> set)
    {
        var row = new Grid { ColumnSpacing = 10 };
        row.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(44) });
        row.ColumnDefinitions.Add(new ColumnDefinition());
        row.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
        row.Children.Add(Sheet.Text(name, secondary: true));
        Grid.SetColumn(slider, 1);
        row.Children.Add(slider);
        Grid.SetColumn(field, 2);
        row.Children.Add(field);
        AutomationProperties.SetName(field, $"{name} level");
        slider.ValueChanged += (_, args) =>
        {
            if (!_syncing)
            {
                set(args.NewValue);
                RequestFrame();
            }
        };
        // A slider drag commits when the pointer lets go; arrow keys commit each step.
        slider.AddHandler(PointerCaptureLostEvent, new PointerEventHandler((_, _) => Commit()), true);
        slider.KeyUp += (_, _) => Commit();
        void ApplyField()
        {
            if (int.TryParse(field.Text.Trim(), NumberStyles.Integer, CultureInfo.CurrentCulture, out var level) &&
                field.Text.Trim() != Math.Round(name == "Red" ? _red : _green).ToString(CultureInfo.CurrentCulture))
            {
                set(Math.Clamp(level, 0, 255));
                Commit();
            }
            Show();
        }
        field.KeyDown += (_, args) => { if (args.Key == Windows.System.VirtualKey.Enter) ApplyField(); };
        field.LostFocus += (_, _) => ApplyField();
        return row;
    }

    // Every red and green level, made once.
    private static WriteableBitmap Square()
    {
        if (s_square is not null) return s_square;
        const int side = 256;
        var pixels = new byte[side * side * 4];
        for (var y = 0; y < side; ++y)
        {
            for (var x = 0; x < side; ++x)
            {
                var index = (y * side + x) * 4;
                pixels[index] = 0;                     // blue
                pixels[index + 1] = (byte)x;           // green
                pixels[index + 2] = (byte)(255 - y);   // red
                pixels[index + 3] = 255;
            }
        }
        var bitmap = new WriteableBitmap(side, side);
        using (var stream = bitmap.PixelBuffer.AsStream())
        {
            stream.Write(pixels, 0, pixels.Length);
        }
        bitmap.Invalidate();
        return s_square = bitmap;
    }
}
