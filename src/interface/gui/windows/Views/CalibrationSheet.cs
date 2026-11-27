using Microsoft.UI.Input;
using Microsoft.UI.Xaml;
using Microsoft.UI.Xaml.Controls;
using Microsoft.UI.Xaml.Media;
using Microsoft.UI.Xaml.Shapes;
using OpenBlood.Model;

namespace OpenBlood.Views;

// Measures a manual calibration level: the user holds the left button on the area and moves the
// mouse in a Z across the surface. The level goes into the unsaved changes.
public sealed partial class CalibrationSheet : Sheet
{
    private enum Phase
    {
        Ready,
        Measuring,
        Finishing,
        Result,
        Failed,
    }

    private readonly DeviceController _controller;
    private readonly TextBlock _instructions = Text("");
    private readonly TextBlock _areaText = new() { HorizontalAlignment = HorizontalAlignment.Center, TextAlignment = TextAlignment.Center };
    private readonly ProgressRing _ring = new() { Width = 32, Height = 32 };
    private readonly Rectangle _outline = new() { RadiusX = 8, RadiusY = 8, StrokeThickness = 2, StrokeDashArray = [4, 3] };
    private readonly Button _use = Accent("Use level");
    private Phase _phase = Phase.Ready;
    private int _level;
    private string _message = "";

    public CalibrationSheet(DeviceController controller) : this(controller, new StackPanel { Spacing = 14, Width = 460 })
    {
    }

    private CalibrationSheet(DeviceController controller, StackPanel body) : base("Automatic calibration", body, [], [])
    {
        _controller = controller;
        CanCancel = true;
        var area = new Grid { Height = 170, Background = new SolidColorBrush(Microsoft.UI.Colors.Transparent) };
        area.Children.Add(_outline);
        area.Children.Add(new StackPanel
        {
            Spacing = 10,
            HorizontalAlignment = HorizontalAlignment.Center,
            VerticalAlignment = VerticalAlignment.Center,
            Children = { _ring, _areaText },
        });
        area.PointerPressed += (_, args) =>
        {
            if (_phase is Phase.Ready or Phase.Failed or Phase.Result && args.GetCurrentPoint(area).Properties.IsLeftButtonPressed)
            {
                area.CapturePointer(args.Pointer);
                SetPhase(Phase.Measuring);
                _controller.StartCalibration();
            }
        };
        area.PointerReleased += (_, args) =>
        {
            area.ReleasePointerCapture(args.Pointer);
            if (_phase == Phase.Measuring)
            {
                SetPhase(Phase.Finishing);
                _controller.FinishCalibration();
            }
        };
        body.Children.Add(_instructions);
        body.Children.Add(area);

        var footer = (Grid)((Grid)Children[0]).Children[1];
        var cancel = Plain("Cancel");
        cancel.MinWidth = 96;
        _use.MinWidth = 96;
        ((StackPanel)footer.Children[1]).Children.Add(cancel);
        ((StackPanel)footer.Children[1]).Children.Add(_use);
        cancel.Click += (_, _) => CancelAndClose();
        Cancelled = () => _controller.CancelCalibration();
        _use.Click += (_, _) =>
        {
            _controller.Settings?.CalibrationLevel = _level;
            Close();
        };

        _controller.CalibrationMeasured += OnMeasured;
        _controller.CalibrationFailed += OnFailed;
        Unloaded += (_, _) =>
        {
            _controller.CalibrationMeasured -= OnMeasured;
            _controller.CalibrationFailed -= OnFailed;
        };
        SetPhase(Phase.Ready);
    }

    private void CancelAndClose()
    {
        _controller.CancelCalibration();
        Close();
    }

    private void OnMeasured(int level)
    {
        _level = level;
        SetPhase(Phase.Result);
    }

    private void OnFailed(string message)
    {
        _message = message;
        SetPhase(Phase.Failed);
    }

    private void SetPhase(Phase phase)
    {
        _phase = phase;
        _instructions.Text = phase switch
        {
            Phase.Ready => "Place the mouse on the surface you use. Measuring replaces the calibration level in your unsaved changes.",
            Phase.Measuring => "Hold the left button on the area below and move the mouse in a Z across the surface. Release before you stop moving.",
            Phase.Finishing => "Reading the result…",
            Phase.Result => "The sensor measured this level for the surface.",
            _ => _message,
        };
        _areaText.Text = phase switch
        {
            Phase.Measuring => "Measuring…",
            Phase.Finishing => "Finishing…",
            Phase.Result => $"Level {_level}",
            _ => "Hold the left button here",
        };
        _areaText.Style = Resource<Style>(phase == Phase.Result ? "SubtitleTextBlockStyle" : "BodyStrongTextBlockStyle");
        var busy = phase is Phase.Measuring or Phase.Finishing;
        _ring.IsActive = busy;
        _ring.Visibility = busy ? Visibility.Visible : Visibility.Collapsed;
        _outline.Stroke = Resource<Brush>(busy ? "AccentFillColorDefaultBrush" : "ControlStrongStrokeColorDefaultBrush");
        _outline.Fill = Resource<Brush>(busy ? "SubtleFillColorSecondaryBrush" : "SubtleFillColorTransparentBrush");
        _use.IsEnabled = phase == Phase.Result;
        CanCancel = !busy;
    }
}
