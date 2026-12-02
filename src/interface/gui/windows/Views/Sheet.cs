using Microsoft.UI.Xaml;
using Microsoft.UI.Xaml.Controls;
using Microsoft.UI.Xaml.Input;
using Microsoft.UI.Xaml.Media;
using Microsoft.UI.Xaml.Media.Imaging;
using OpenBlood.Model;
using Windows.System;

namespace OpenBlood.Views;

// A modal sheet in the window's palette. ContentDialog puts its primary button on the left and
// uses its own gray surface; the macOS and Linux apps confirm on the right.
public partial class Sheet : Grid
{
    public Sheet(string? title, UIElement content, IEnumerable<FrameworkElement> leading, IEnumerable<Button> trailing, bool centerButtons = false, double maxWidth = 760)
    {
        Background = Resource<Brush>("SmokeBrush");
        IsTabStop = true;
        KeyDown += (_, args) =>
        {
            if (args.Key == VirtualKey.Escape && CanCancel)
            {
                args.Handled = true;
                Cancel();
            }
        };

        var body = new StackPanel { Spacing = 16, Padding = new Thickness(24, 22, 24, 22) };
        if (title is not null)
        {
            body.Children.Add(new TextBlock { Text = title, Style = Resource<Style>("SubtitleTextBlockStyle"), TextWrapping = TextWrapping.Wrap });
        }
        body.Children.Add(content);

        var footer = new Grid { ColumnSpacing = 8, Padding = new Thickness(24, 16, 24, 16), Background = Resource<Brush>("SheetFooterBrush") };
        footer.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
        footer.ColumnDefinitions.Add(new ColumnDefinition());
        footer.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
        var left = new StackPanel { Orientation = Orientation.Horizontal, Spacing = 8 };
        foreach (var element in leading)
        {
            left.Children.Add(element);
        }
        var right = new StackPanel { Orientation = Orientation.Horizontal, Spacing = 8 };
        foreach (var button in trailing)
        {
            button.MinWidth = 96;
            right.Children.Add(button);
        }
        footer.Children.Add(left);
        if (centerButtons)
        {
            right.HorizontalAlignment = HorizontalAlignment.Center;
            SetColumnSpan(right, 3);
        }
        else
        {
            SetColumn(right, 2);
        }
        footer.Children.Add(right);

        var card = new Grid
        {
            HorizontalAlignment = HorizontalAlignment.Center,
            VerticalAlignment = VerticalAlignment.Center,
            CornerRadius = new CornerRadius(8),
            Background = Resource<Brush>("SheetBrush"),
            BorderBrush = Resource<Brush>("SheetBorderBrush"),
            BorderThickness = new Thickness(1),
            MaxWidth = maxWidth,
        };
        // A sheet taller than the window scrolls its body and keeps the buttons in view.
        card.RowDefinitions.Add(new RowDefinition());
        card.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto });
        card.Children.Add(new ScrollViewer { Content = body, VerticalScrollBarVisibility = ScrollBarVisibility.Auto });
        SizeChanged += (_, _) => card.MaxHeight = Math.Max(0, ActualHeight - 24);
        SetRow(footer, 1);
        card.Children.Add(footer);
        Children.Add(card);
        Loaded += (_, _) => Focus(FocusState.Programmatic);
    }

    // Escape closes sheets that nothing waits on.
    public bool CanCancel { get; set; } = true;

    public Action? Cancelled { get; set; }

    public void Show() => MainWindow.Current?.ShowSheet(this);

    public void Close() => MainWindow.Current?.CloseSheet(this);

    private void Cancel()
    {
        Cancelled?.Invoke();
        Close();
    }

    public static T Resource<T>(string key) => (T)Application.Current.Resources[key];

    public static Button Accent(string text) => new() { Content = text, Style = Resource<Style>("AccentButtonStyle") };

    public static Button Plain(string text) => new() { Content = text };

    public static TextBlock Text(string text, string style = "BodyTextBlockStyle", bool secondary = false) => new()
    {
        Text = text,
        Style = Resource<Style>(style),
        TextWrapping = TextWrapping.Wrap,
        Foreground = Resource<Brush>(secondary ? "TextFillColorSecondaryBrush" : "TextFillColorPrimaryBrush"),
    };
}

public static class Sheets
{
    public static Sheet Message(string title, string message)
    {
        var ok = Sheet.Accent("OK");
        var sheet = new Sheet(title, new StackPanel { MaxWidth = 420, Children = { Sheet.Text(message) } }, [], [ok]);
        ok.Click += (_, _) => sheet.Close();
        return sheet;
    }

    public static Sheet About()
    {
        static TextBlock Center(TextBlock block)
        {
            block.HorizontalAlignment = HorizontalAlignment.Center;
            block.TextAlignment = TextAlignment.Center;
            return block;
        }
        var version = typeof(App).Assembly.GetName().Version;
        // The links differ in length, so each gets its own line.
        var links = new StackPanel { HorizontalAlignment = HorizontalAlignment.Center };
        links.Children.Add(new HyperlinkButton { Content = "GitHub", NavigateUri = new Uri("https://github.com/tirlarim/open-blood"), HorizontalAlignment = HorizontalAlignment.Center });
        links.Children.Add(new HyperlinkButton { Content = "openblood20k@gmail.com", NavigateUri = new Uri("mailto:openblood20k@gmail.com"), HorizontalAlignment = HorizontalAlignment.Center });
        var content = new StackPanel
        {
            Spacing = 6,
            Width = 320,
            Children =
            {
                new Image { Source = new BitmapImage(new Uri("ms-appx:///Assets/OpenBlood.png")), Width = 64, Height = 64 },
                Center(Sheet.Text("OpenBlood", "SubtitleTextBlockStyle")),
                Center(Sheet.Text($"Version {version?.Major}.{version?.Minor}.{version?.Build}", secondary: true)),
                new MenuFlyoutSeparator { Margin = new Thickness(0, 8, 0, 8) },
                Center(Sheet.Text("Tirlarim", "BodyStrongTextBlockStyle")),
                links,
                Center(Sheet.Text("PolyForm Noncommercial 1.0.0 · © 2026 Tirlarim", "CaptionTextBlockStyle", secondary: true)),
            },
        };
        var ok = Sheet.Accent("OK");
        var sheet = new Sheet(null, content, [], [ok], centerButtons: true);
        ok.Click += (_, _) => sheet.Close();
        return sheet;
    }

    // Asks before a firmware install, which resets the mouse settings. `animations` turns on the
    // lighting animation patch; for the current image, the sheet installs only the patch.
    public static Sheet Firmware(DeviceController controller, bool recovery, FirmwareImage? preselected = null, bool animations = false)
    {
        var images = controller.Screen.FirmwareImages;
        var addsAnimations = !recovery && preselected is not null && controller.IsCurrentImage(preselected);
        var choices = recovery ? images
            : addsAnimations ? [preselected!]
            : images.Where(image => !controller.IsCurrentImage(image)).ToList();
        var picker = new ComboBox { MinWidth = 240 };
        foreach (var image in choices)
        {
            picker.Items.Add(image.Title);
        }
        picker.SelectedIndex = Math.Max(0, preselected is null ? 0 : choices.IndexOf(preselected));
        var filename = new TextBlock { Style = Sheet.Resource<Style>("CaptionTextBlockStyle"), HorizontalAlignment = HorizontalAlignment.Right, VerticalAlignment = VerticalAlignment.Center };
        void ShowFilename() => filename.Text = picker.SelectedIndex >= 0 ? choices[picker.SelectedIndex].Filename : "";
        picker.SelectionChanged += (_, _) => ShowFilename();
        ShowFilename();

        var details = new Grid
        {
            ColumnSpacing = 16,
            RowSpacing = 10,
            Padding = new Thickness(16, 12, 16, 12),
            CornerRadius = new CornerRadius(6),
            Background = Sheet.Resource<Brush>("CardBackgroundFillColorSecondaryBrush"),
            BorderBrush = Sheet.Resource<Brush>("CardStrokeColorDefaultBrush"),
            BorderThickness = new Thickness(1),
        };
        details.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
        details.ColumnDefinitions.Add(new ColumnDefinition());
        void Row(int row, string label, FrameworkElement value)
        {
            details.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto });
            var title = Sheet.Text(label, secondary: true);
            title.VerticalAlignment = VerticalAlignment.Center;
            Grid.SetRow(title, row);
            details.Children.Add(title);
            value.HorizontalAlignment = HorizontalAlignment.Right;
            Grid.SetRow(value, row);
            Grid.SetColumn(value, 1);
            details.Children.Add(value);
        }
        Row(0, "Detected model", Sheet.Text($"Bloody {controller.ModelName}"));
        Row(1, "Firmware", picker);
        Row(2, "Image", filename);

        // A mode switch keeps the animations by default when the mouse has them.
        var toggle = new ToggleSwitch { IsOn = animations };
        var toggleNote = Sheet.Text("", "CaptionTextBlockStyle", secondary: true);
        var animationOption = new StackPanel { Spacing = 2, Children = { toggle, toggleNote } };
        void ShowAnimationOption()
        {
            var image = picker.SelectedIndex >= 0 ? choices[picker.SelectedIndex] : null;
            animationOption.Visibility = !recovery && !addsAnimations && image?.SupportsAnimations == true ? Visibility.Visible : Visibility.Collapsed;
            var wheel = image?.SupportsWheelColors == true;
            toggle.Header = wheel ? "Lighting animations and wheel colors" : "Lighting animations";
            toggleNote.Text = wheel
                ? "Adds the animation presets and editor to the Effect menu, and a color for the scroll wheel. They run on the mouse's processor."
                : "Adds the animation presets and editor to the Effect menu. The animations run on the mouse's processor.";
        }
        picker.SelectionChanged += (_, _) => ShowAnimationOption();
        ShowAnimationOption();

        var confirm = Sheet.Accent(recovery ? "Restore firmware" : addsAnimations ? "Install" : "Switch mode");
        var cancel = Sheet.Plain("Cancel");
        var sheet = new Sheet(recovery ? "Restore factory firmware?" : addsAnimations ? $"Install {preselected!.LightingFeatures}?" : "Switch programming mode?", new StackPanel
        {
            Spacing = 16,
            Width = 460,
            Children =
            {
                Sheet.Text(recovery
                    ? "Recovery resets the mouse to factory settings. Keep it connected until it restarts."
                    : addsAnimations
                    ? $"This installs the same firmware with {preselected!.LightingFeatures} and resets the mouse settings. Keep the mouse connected until it restarts."
                    : "Switching modes installs factory firmware and resets the mouse settings. Keep the mouse connected until it restarts."),
                details,
                animationOption,
            },
        }, [], [cancel, confirm]);
        cancel.Click += (_, _) => sheet.Close();
        confirm.Click += (_, _) =>
        {
            sheet.Close();
            if (picker.SelectedIndex >= 0)
            {
                controller.InstallFirmware(choices[picker.SelectedIndex], !recovery && (addsAnimations || toggle.IsOn));
            }
        };
        return sheet;
    }
}
