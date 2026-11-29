using Microsoft.UI;
using Microsoft.UI.Xaml;
using Microsoft.UI.Xaml.Controls;
using Microsoft.UI.Xaml.Input;
using Microsoft.UI.Xaml.Media;
using Microsoft.UI.Xaml.Shapes;
using OpenBlood.Model;
using Windows.Foundation;
using Windows.UI;

namespace OpenBlood.Views;

// The animation that the lighting editor edits, shared by its fields and graphs.
public sealed class AnimationEditor(LightingAnimation animation, int selectedColor)
{
    public LightingAnimation Animation { get; } = animation;
    public int SelectedColor { get; set; } = selectedColor;
    // The time window of the graphs, which stays put while a handle is dragged.
    public double? FrozenSpan { get; set; }
    public double Span => FrozenSpan ?? Animation.Span;

    public event Action? Changed;

    public void Edit(Action change)
    {
        change();
        Changed?.Invoke();
    }
}

// One channel over time with the handles that edit it, three small channel lines for the
// Lighting card, or the mixed color strip. Drawn with shapes, which WinUI provides without
// Win2D.
public sealed partial class LightingGraph : Canvas
{
    public enum GraphKind
    {
        Graph,
        Sparkline,
        Strip,
    }

    public const double PlotLeading = 26;
    public const double PlotTrailing = 10;
    public static readonly Color[] ChannelColors = [Color.FromArgb(255, 0xff, 0x45, 0x3a), Color.FromArgb(255, 0x32, 0xd7, 0x4b), Color.FromArgb(255, 0x0a, 0x84, 0xff)];
    private static readonly Color Chrome = Color.FromArgb(255, 0x10, 0x10, 0x12);

    private enum Handle
    {
        None,
        High,
        Low,
        Level,
        Cycle,
        Shift,
        Point,
    }

    private readonly GraphKind _kind;
    private readonly int _channel;
    private readonly AnimationEditor? _editor;
    private LightingAnimation? _animation;
    private Handle _dragged = Handle.None;
    private int _draggedColor;

    public LightingGraph(GraphKind kind, AnimationEditor? editor = null, int channel = 0)
    {
        _kind = kind;
        _editor = editor;
        _channel = channel;
        Background = new SolidColorBrush(Colors.Transparent);
        SizeChanged += (_, _) => Redraw();
        if (editor is not null)
        {
            // The graph lives as long as its sheet, which owns the editor.
            editor.Changed += Redraw;
        }
        if (kind == GraphKind.Graph && editor is not null)
        {
            PointerPressed += OnPointerPressed;
            PointerMoved += (_, args) =>
            {
                if (_dragged != Handle.None)
                {
                    Move(args.GetCurrentPoint(this).Position);
                }
            };
            PointerReleased += (_, _) => EndDrag();
            PointerCaptureLost += (_, _) => EndDrag();
        }
    }

    // The animation to draw without an editor.
    public LightingAnimation? Animation
    {
        get => _animation;
        set
        {
            _animation = value;
            Redraw();
        }
    }

    private LightingAnimation? Shown => _editor?.Animation ?? _animation;
    private double Span => _editor?.Span ?? _animation?.Span ?? 1;

    private Rect Plot
    {
        get
        {
            var top = Shown?.UsesChannels == true ? 20 : 8;
            return new Rect(PlotLeading, top, Math.Max(1, ActualWidth - PlotLeading - PlotTrailing), Math.Max(1, ActualHeight - top - 16));
        }
    }

    private double X(double time) => Plot.Left + Plot.Width * time / Span;
    private double Y(double value) => Plot.Bottom - Plot.Height * value / 255;
    private int Level(double y) => Math.Clamp((int)Math.Round(255 * (Plot.Bottom - y) / Plot.Height), 0, 255);
    private double Time(double x) => Math.Clamp((x - Plot.Left) / Plot.Width * Span, 0, Span);

    private List<(Handle Handle, int Color, Point Position)> Handles()
    {
        var animation = Shown!;
        var plot = Plot;
        var result = new List<(Handle, int, Point)>();
        if (!animation.UsesChannels)
        {
            for (var color = 0; color < animation.Palette.Length; ++color)
            {
                result.Add((Handle.Point, color, new Point(X(color), Y(animation.Component(color, _channel)))));
            }
            return result;
        }
        var settings = animation.Channels[_channel];
        if (settings.Curve == "constant")
        {
            result.Add((Handle.Level, 0, new Point(plot.Right, Y(settings.High))));
            return result;
        }
        result.Add((Handle.High, 0, new Point(plot.Right, Y(settings.High))));
        result.Add((Handle.Low, 0, new Point(plot.Right, Y(settings.Low))));
        if (settings.Speed > 0)
        {
            result.Add((Handle.Cycle, 0, new Point(X(Math.Min(settings.CycleBreaths, Span)), plot.Top - 12)));
            var peak = animation.Peak(_channel);
            result.Add((Handle.Shift, 0, new Point(X(peak), Y(animation.Value(_channel, peak)))));
        }
        return result;
    }

    private void OnPointerPressed(object sender, PointerRoutedEventArgs args)
    {
        if (_editor is null || Shown is null)
        {
            return;
        }
        var point = args.GetCurrentPoint(this).Position;
        var nearest = 12.0;
        _dragged = Handle.None;
        foreach (var (handle, color, position) in Handles())
        {
            var distance = Math.Sqrt(Math.Pow(position.X - point.X, 2) + Math.Pow(position.Y - point.Y, 2));
            if (distance <= nearest)
            {
                nearest = distance;
                _dragged = handle;
                _draggedColor = color;
            }
        }
        if (_dragged == Handle.None)
        {
            return;
        }
        CapturePointer(args.Pointer);
        args.Handled = true;
        _editor.FrozenSpan = _editor.Animation.Span;
        if (_dragged == Handle.Point)
        {
            _editor.SelectedColor = _draggedColor;
        }
        Move(point);
    }

    private void EndDrag()
    {
        if (_dragged == Handle.None || _editor is null)
        {
            return;
        }
        _dragged = Handle.None;
        _editor.Edit(() => _editor.FrozenSpan = null);
    }

    private void Move(Point point)
    {
        var editor = _editor!;
        var channels = editor.Animation.Channels;
        var settings = channels[_channel];
        editor.Edit(() =>
        {
            switch (_dragged)
            {
                case Handle.High:
                    channels[_channel] = settings with { High = Level(point.Y) };
                    break;
                case Handle.Low:
                    channels[_channel] = settings with { Low = Level(point.Y) };
                    break;
                case Handle.Level:
                    channels[_channel] = settings with { High = Level(point.Y), Low = Level(point.Y) };
                    break;
                case Handle.Cycle:
                    var breaths = Math.Max(Time(point.X), 0.5);
                    channels[_channel] = settings with { Speed = Math.Clamp((int)Math.Round(128 / breaths), 1, 255) };
                    break;
                case Handle.Shift:
                    var phase = (LightingAnimation.PeakPhase(settings) - Time(point.X) / settings.CycleBreaths) * 256;
                    channels[_channel] = settings with { Phase = ((int)Math.Round(phase) % 256 + 256) % 256 };
                    break;
                case Handle.Point:
                    editor.Animation.SetComponent(_draggedColor, _channel, Level(point.Y));
                    break;
            }
        });
    }

    private void Redraw()
    {
        Children.Clear();
        if (Shown is null || ActualWidth <= 0 || ActualHeight <= 0)
        {
            return;
        }
        switch (_kind)
        {
            case GraphKind.Graph:
                DrawGraph();
                break;
            case GraphKind.Sparkline:
                DrawSparkline();
                break;
            case GraphKind.Strip:
                DrawStrip();
                break;
        }
    }

    private static SolidColorBrush Brush(Color color, double opacity = 1) =>
        new(Color.FromArgb((byte)Math.Round(color.A * opacity), color.R, color.G, color.B));

    private static SolidColorBrush White(double opacity) => Brush(Colors.White, opacity);

    private void Add(UIElement element, double left = 0, double top = 0)
    {
        SetLeft(element, left);
        SetTop(element, top);
        Children.Add(element);
    }

    private void Line(Point from, Point to, Brush stroke, double thickness = 1, DoubleCollection? dashes = null) =>
        Add(new Line { X1 = from.X, Y1 = from.Y, X2 = to.X, Y2 = to.Y, Stroke = stroke, StrokeThickness = thickness, StrokeDashArray = dashes });

    // Text centred on a point, or ending or starting at it.
    private void Label(string text, Point point, Brush foreground, HorizontalAlignment alignment = HorizontalAlignment.Center, bool bold = false)
    {
        if (text.Length == 0)
        {
            return;
        }
        var block = new TextBlock { Text = text, FontSize = 10, Foreground = foreground, FontWeight = bold ? Microsoft.UI.Text.FontWeights.SemiBold : Microsoft.UI.Text.FontWeights.Normal };
        block.Measure(new Size(double.PositiveInfinity, double.PositiveInfinity));
        var width = block.DesiredSize.Width;
        var left = alignment switch
        {
            HorizontalAlignment.Right => point.X - width,
            HorizontalAlignment.Left => point.X,
            _ => point.X - width / 2,
        };
        Add(block, left, point.Y - block.DesiredSize.Height / 2);
    }

    private void Circle(Point point, Color color, bool large = false)
    {
        var radius = large ? 6.0 : 5.0;
        Add(new Ellipse { Width = 2 * radius, Height = 2 * radius, Fill = Brush(Chrome), Stroke = Brush(color), StrokeThickness = 2 },
            point.X - radius, point.Y - radius);
    }

    private void Diamond(Point point, Color color) => Add(new Polygon
    {
        Points = { new(point.X, point.Y - 6), new(point.X + 6, point.Y), new(point.X, point.Y + 6), new(point.X - 6, point.Y) },
        Fill = Brush(color),
        Stroke = White(1),
        StrokeThickness = 1.5,
    });

    // The dragged value in a bubble above the handle, or below it near the top.
    private void Callout(string text, Point point)
    {
        var bubble = new Border
        {
            Background = White(1),
            CornerRadius = new CornerRadius(5),
            Padding = new Thickness(6, 2, 6, 3),
            Child = new TextBlock { Text = text, FontSize = 11, FontWeight = Microsoft.UI.Text.FontWeights.SemiBold, Foreground = Brush(Colors.Black) },
        };
        bubble.Measure(new Size(double.PositiveInfinity, double.PositiveInfinity));
        var size = bubble.DesiredSize;
        var left = Math.Clamp(point.X - size.Width / 2, 0, Math.Max(0, ActualWidth - size.Width));
        var above = point.Y - size.Height - 10;
        Add(bubble, left, above >= 0 ? above : point.Y + 10);
    }

    private void DrawGraph()
    {
        var animation = Shown!;
        var plot = Plot;
        var color = ChannelColors[_channel];
        var palette = !animation.UsesChannels;
        var span = Span;

        // Grid and axes. The palette marks colors; channels mark breaths.
        var labelStep = span > 8 ? 2 : 1;
        var last = (int)span;
        for (var mark = 0; mark <= last; ++mark)
        {
            Line(new Point(X(mark), plot.Top), new Point(X(mark), plot.Bottom), White(mark == 0 ? 0.25 : 0.07));
            var text = palette
                ? mark < animation.Palette.Length ? $"{mark + 1}" : ""
                : mark % labelStep == 0 ? mark == last ? $"{mark} breaths" : $"{mark}" : "";
            Label(text, new Point(X(mark), plot.Bottom + 9), White(0.5), mark == last ? HorizontalAlignment.Right : HorizontalAlignment.Center);
        }
        foreach (var value in new[] { 0, 255 })
        {
            Label($"{value}", new Point(plot.Left - 13, Y(value)), White(0.5));
        }

        // The curve.
        const int samples = 500;
        var curve = new Polyline { Stroke = Brush(color), StrokeThickness = 2, StrokeLineJoin = PenLineJoin.Round };
        var fill = new Polygon
        {
            Fill = new LinearGradientBrush
            {
                StartPoint = new Point(0, 0),
                EndPoint = new Point(0, 1),
                GradientStops = { new GradientStop { Color = Brush(color, 0.35).Color, Offset = 0 }, new GradientStop { Color = Brush(color, 0.03).Color, Offset = 1 } },
            },
        };
        fill.Points.Add(new Point(plot.Left, plot.Bottom));
        for (var step = 0; step <= samples; ++step)
        {
            var time = span * step / samples;
            var point = new Point(X(time), Y(animation.Value(_channel, time)));
            curve.Points.Add(point);
            fill.Points.Add(point);
        }
        fill.Points.Add(new Point(plot.Right, plot.Bottom));
        Add(fill);
        Add(curve);

        var settings = animation.Channels[_channel];
        var selected = _editor?.SelectedColor ?? -1;
        foreach (var (handle, index, point) in Handles())
        {
            switch (handle)
            {
                case Handle.Point:
                    Circle(point, index == selected ? Colors.White : color, index == selected);
                    if (_dragged == Handle.Point && _draggedColor == index)
                    {
                        Callout($"Color {index + 1}: {(int)animation.Component(index, _channel)}", point);
                    }
                    break;
                case Handle.High or Handle.Low or Handle.Level:
                    Line(new Point(plot.Left, point.Y), new Point(plot.Right, point.Y), White(0.35), 1, [3, 3]);
                    Circle(point, Colors.White);
                    var name = handle == Handle.High ? "High" : handle == Handle.Low ? "Low" : "Level";
                    Label(name, new Point(plot.Right - 12, point.Y + (handle == Handle.High ? 9 : -9)), White(0.6), HorizontalAlignment.Right);
                    if (_dragged == handle)
                    {
                        Callout($"{name} {(handle == Handle.Low ? settings.Low : settings.High)}", point);
                    }
                    break;
                case Handle.Cycle:
                    Add(new Polyline
                    {
                        Points = { new(plot.Left, point.Y + 4), new(plot.Left, point.Y), point },
                        Stroke = Brush(color, 0.8),
                        StrokeThickness = 1.5,
                    });
                    Circle(point, color);
                    Label("1 cycle", new Point(point.X + 9, point.Y), Brush(color), HorizontalAlignment.Left, bold: true);
                    if (_dragged == handle)
                    {
                        Callout($"{Math.Round(settings.CycleBreaths, 1)} breaths", point);
                    }
                    break;
                case Handle.Shift:
                    Diamond(point, color);
                    if (_dragged == handle)
                    {
                        Callout($"Shift {(int)Math.Round(settings.Phase * 360.0 / 256)}°", point);
                    }
                    break;
            }
        }
    }

    private void DrawSparkline()
    {
        var animation = Shown!;
        var span = Span;
        for (var channel = 0; channel < 3; ++channel)
        {
            var line = new Polyline { Stroke = Brush(ChannelColors[channel]), StrokeThickness = 1.5, StrokeLineJoin = PenLineJoin.Round };
            for (var step = 0; step <= 120; ++step)
            {
                line.Points.Add(new Point(ActualWidth * step / 120, (ActualHeight - 2) * (1 - animation.Value(channel, span * step / 120) / 255) + 1));
            }
            Add(line);
        }
    }

    private void DrawStrip()
    {
        var animation = Shown!;
        var leading = _editor is null ? 0 : PlotLeading;
        var trailing = _editor is null ? 0 : PlotTrailing;
        var span = Span;
        const int samples = 300;
        var gradient = new LinearGradientBrush { StartPoint = new Point(0, 0.5), EndPoint = new Point(1, 0.5) };
        for (var step = 0; step <= samples; ++step)
        {
            var time = span * step / samples;
            gradient.GradientStops.Add(new GradientStop
            {
                Offset = (double)step / samples,
                Color = Color.FromArgb(255, Byte(animation.Value(0, time)), Byte(animation.Value(1, time)), Byte(animation.Value(2, time))),
            });
        }
        Add(new Rectangle
        {
            Width = Math.Max(0, ActualWidth - leading - trailing),
            Height = ActualHeight,
            RadiusX = 4,
            RadiusY = 4,
            Fill = gradient,
            Stroke = White(0.15),
            StrokeThickness = 1,
        }, leading);
    }

    private static byte Byte(double value) => (byte)Math.Clamp((int)value, 0, 255);
}
