using System.Runtime.InteropServices;
using Microsoft.UI;
using Microsoft.UI.Windowing;
using Microsoft.UI.Xaml;
using Microsoft.UI.Xaml.Input;
using OpenBlood.Model;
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
        _controller.Refresh();

        // --snapshot <file> [seconds] draws the window's XAML into a PNG and quits, for
        // documentation and checks in virtual machines where screen capture is unreliable.
        var arguments = Environment.GetCommandLineArgs();
        var snapshot = Array.IndexOf(arguments, "--snapshot");
        if (snapshot >= 0 && snapshot + 1 < arguments.Length)
        {
            var delay = snapshot + 2 < arguments.Length && double.TryParse(arguments[snapshot + 2], out var seconds) ? seconds : 6;
            Root.Loaded += async (_, _) =>
            {
                await Task.Delay(TimeSpan.FromSeconds(delay));
                await SaveSnapshot(arguments[snapshot + 1]);
                Application.Current.Exit();
            };
        }
    }

    private async Task SaveSnapshot(string path)
    {
        var bitmap = new Microsoft.UI.Xaml.Media.Imaging.RenderTargetBitmap();
        await bitmap.RenderAsync(Root);
        var pixels = await bitmap.GetPixelsAsync();
        var dpi = 96 * Root.XamlRoot.RasterizationScale;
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
