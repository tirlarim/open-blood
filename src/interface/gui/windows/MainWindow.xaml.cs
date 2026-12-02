using System.Runtime.InteropServices;
using System.Text.Json.Nodes;
using Microsoft.UI;
using Microsoft.UI.Windowing;
using Microsoft.UI.Xaml;
using Microsoft.UI.Xaml.Input;
using OpenBlood.Model;
using OpenBlood.Service;
using OpenBlood.Views;
using Windows.Graphics;

namespace OpenBlood;

public sealed partial class MainWindow : Window
{
    private const int DefaultWidth = 1100;
    private const int DefaultHeight = 760;

    [DllImport("user32.dll")]
    private static extern uint GetDpiForWindow(IntPtr hWnd);

    private readonly DeviceController _controller;
    private readonly SettingsView _settings;
    private ScreenKind? _shownKind;

    public static new MainWindow? Current { get; private set; }

    public MainWindow()
    {
        InitializeComponent();
        Current = this;
        ExtendsContentIntoTitleBar = true;
        SetTitleBar(AppTitleBar);
        // The caption buttons follow the system theme unless told otherwise, which leaves dark
        // glyphs on the dark title bar.
        AppWindow.TitleBar.PreferredTheme = TitleBarTheme.Dark;
        AppWindow.SetIcon("Assets/AppIcon.ico");

        var scale = GetDpiForWindow(Win32Interop.GetWindowFromWindowId(AppWindow.Id)) / 96.0;
        AppWindow.Resize(new SizeInt32((int)(DefaultWidth * scale), (int)(DefaultHeight * scale)));
        if (AppWindow.Presenter is OverlappedPresenter presenter)
        {
            presenter.PreferredMinimumWidth = (int)(620 * scale);
            presenter.PreferredMinimumHeight = (int)(480 * scale);
        }

        _controller = new DeviceController(DispatcherQueue);
        _settings = new SettingsView(_controller);
        _controller.Changed += UpdateScreen;
        _controller.ErrorOccurred += message => ShowSheet(Sheets.Message("OpenBlood", message));
        _controller.QuitReady += Close;
        AppWindow.Closing += (_, args) =>
        {
            if (!_controller.RequestQuit())
            {
                args.Cancel = true;
                AppTitleBar.Title = "OpenBlood — finishing the write";
            }
        };
        UpdateScreen();

        // --render <screens.json> <directory> draws every screen of a sample file
        // (resources/screens) into PNGs from sample service replies, without a mouse.
        var arguments = Environment.GetCommandLineArgs();
        var render = Array.IndexOf(arguments, "--render");
        if (render >= 0 && render + 2 < arguments.Length
            && JsonNode.Parse(File.ReadAllText(arguments[render + 1])) is JsonObject sample)
        {
            ServiceClient.SampleReplies = sample["replies"] as JsonObject;
            Root.Loaded += async (_, _) =>
            {
                await RenderScreens(sample, arguments[render + 2]);
                Application.Current.Exit();
            };
        }
        _controller.Refresh();

        // --snapshot <file> [seconds] draws the window's XAML into a PNG and quits, for
        // documentation and checks in virtual machines where screen capture is unreliable.
        var snapshot = Array.IndexOf(arguments, "--snapshot");
        if (snapshot >= 0 && snapshot + 1 < arguments.Length)
        {
            var delay = snapshot + 2 < arguments.Length && double.TryParse(arguments[snapshot + 2], out var seconds) ? seconds : 6;
            Root.Loaded += async (_, _) =>
            {
                await Task.Delay(TimeSpan.FromSeconds(delay));
                await SaveSnapshot(Root, arguments[snapshot + 1]);
                Application.Current.Exit();
            };
        }
    }

    private async Task RenderScreens(JsonObject sample, string directory)
    {
        var replies = sample["replies"] as JsonObject ?? [];
        Directory.CreateDirectory(directory);
        foreach (var screen in (sample["screens"] as JsonArray ?? []).OfType<JsonObject>())
        {
            var screenReplies = (JsonObject)replies.DeepClone();
            foreach (var (method, reply) in screen["replies"] as JsonObject ?? [])
            {
                screenReplies[method] = reply?.DeepClone();
            }
            ServiceClient.SampleReplies = screenReplies;
            SheetLayer.Children.Clear();
            var scale = Root.XamlRoot.RasterizationScale;
            var narrow = screen["layout"]?.GetValue<string>() == "narrow";
            var (width, height) = narrow ? (760, 1150) : (DefaultWidth, 700);
            // Windows controls are taller, so a screen can set a height of its own for Windows.
            if ((screen["windowsHeight"] ?? screen["height"]) is JsonValue screenHeight)
            {
                height = screenHeight.GetValue<int>();
            }
            AppWindow.ResizeClient(new SizeInt32((int)(width * scale), (int)((height + AppTitleBar.ActualHeight) * scale)));
            // Windows keeps a window within the screen, which can be shorter than the narrow
            // page. The page takes its size anyway, and the render draws all of it.
            Page.Width = width;
            Page.Height = height;
            Page.VerticalAlignment = VerticalAlignment.Top;

            // A refresh waits for the one running, such as the startup read.
            while (_controller.Busy) await Task.Delay(100);
            _controller.Refresh();
            while (_controller.Busy || _controller.Screen.Kind == ScreenKind.Loading) await Task.Delay(100);
            ShowSample(screen["dialog"] as JsonObject);
            await Task.Delay(700);

            var id = screen["id"]?.GetValue<string>() ?? "screen";
            await SaveSnapshot(Page, Path.Combine(directory, id + ".png"));
        }
        ServiceClient.SampleReplies = null;
    }

    // Opens the dialog of a rendered sample screen.
    private void ShowSample(JsonObject? dialog)
    {
        var otherImage = _controller.Screen.FirmwareImages.FirstOrDefault(image => !_controller.IsCurrentImage(image));
        switch (dialog?["kind"]?.GetValue<string>())
        {
            case "assign" when _controller.Settings is { } settings:
                new AssignmentSheet(settings, dialog["input"]?.GetValue<string>() ?? "left", dialog["category"]?.GetValue<string>()).Show();
                break;
            case "switch-mode" when otherImage is not null:
                Sheets.Firmware(_controller, recovery: false, otherImage, animations: true).Show();
                break;
            case "lighting" when _controller.Settings is { HasAnimations: true } settings:
                var animation = dialog["preset"]?.GetValue<string>() is { } preset ? settings.PresetAnimation(preset) : settings.Animation;
                new LightingEditorSheet(animation!, settings.Limits.LightingCurves, dialog["color"]?.GetValue<int>() ?? 0, _ => { }).Show();
                break;
            case "calibrate":
                new CalibrationSheet(_controller).Show();
                break;
            case "recover":
                Sheets.Firmware(_controller, recovery: true).Show();
                break;
            case "about":
                Sheets.About().Show();
                break;
            case "wheel" when _settings.WheelSample((dialog["slot"]?.GetValue<int>() ?? 1) - 1) is { } wheel:
                ShowWheelSample(wheel.Picker, wheel.Anchor);
                break;
        }
    }

    // Draws a wheel picker above its swatch, where its flyout opens.
    private void ShowWheelSample(FrameworkElement picker, FrameworkElement anchor)
    {
        Root.UpdateLayout();
        var layer = new Microsoft.UI.Xaml.Controls.Canvas();
        layer.Children.Add(picker);
        SheetLayer.Children.Add(layer);
        picker.Measure(new Windows.Foundation.Size(double.PositiveInfinity, double.PositiveInfinity));
        var size = picker.DesiredSize;
        var at = anchor.TransformToVisual(SheetLayer).TransformPoint(new Windows.Foundation.Point(0, 0));
        var left = at.X + anchor.ActualWidth / 2 - size.Width / 2;
        Microsoft.UI.Xaml.Controls.Canvas.SetLeft(picker, Math.Clamp(left, 8, Math.Max(8, SheetLayer.ActualWidth - size.Width - 8)));
        Microsoft.UI.Xaml.Controls.Canvas.SetTop(picker, Math.Max(8, at.Y - size.Height - 8));
    }

    private static async Task SaveSnapshot(UIElement element, string path)
    {
        var bitmap = new Microsoft.UI.Xaml.Media.Imaging.RenderTargetBitmap();
        await bitmap.RenderAsync(element);
        var pixels = await bitmap.GetPixelsAsync();
        var dpi = 96 * element.XamlRoot.RasterizationScale;
        using var stream = new Windows.Storage.Streams.InMemoryRandomAccessStream();
        var encoder = await Windows.Graphics.Imaging.BitmapEncoder.CreateAsync(Windows.Graphics.Imaging.BitmapEncoder.PngEncoderId, stream);
        encoder.SetPixelData(Windows.Graphics.Imaging.BitmapPixelFormat.Bgra8, Windows.Graphics.Imaging.BitmapAlphaMode.Premultiplied,
            (uint)bitmap.PixelWidth, (uint)bitmap.PixelHeight, dpi, dpi,
            System.Runtime.InteropServices.WindowsRuntime.WindowsRuntimeBufferExtensions.ToArray(pixels));
        await encoder.FlushAsync();
        stream.Seek(0);
        Directory.CreateDirectory(Path.GetDirectoryName(Path.GetFullPath(path))!);
        using var file = File.Create(path);
        await System.IO.WindowsRuntimeStreamExtensions.AsStreamForRead(stream).CopyToAsync(file);
    }

    public void ShowSheet(UIElement sheet) => SheetLayer.Children.Add(sheet);

    public void CloseSheet(UIElement sheet) => SheetLayer.Children.Remove(sheet);

    private void UpdateScreen()
    {
        var screen = _controller.Screen;
        if (screen.Kind == ScreenKind.Connected)
        {
            if (_shownKind != ScreenKind.Connected)
            {
                Host.Content = _settings;
            }
            _settings.Update();
        }
        else if (_shownKind != screen.Kind || screen.Kind is ScreenKind.Error or ScreenKind.ServiceUnavailable or ScreenKind.Recovery or ScreenKind.Loading)
        {
            Host.Content = StatusView.For(_controller);
        }
        _shownKind = screen.Kind;
    }

    private void OnRefreshAccelerator(KeyboardAccelerator sender, KeyboardAcceleratorInvokedEventArgs args)
    {
        args.Handled = true;
        _controller.Refresh();
    }

    private void OnApplyAccelerator(KeyboardAccelerator sender, KeyboardAcceleratorInvokedEventArgs args)
    {
        args.Handled = true;
        if (_controller.CanApply)
        {
            _controller.Apply();
        }
    }
}
