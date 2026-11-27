using Microsoft.UI.Xaml;
using Microsoft.UI.Xaml.Controls;
using Microsoft.UI.Xaml.Media;
using OpenBlood.Model;

namespace OpenBlood.Views;

// A state without settings: loading, no mouse, several mice, no service, errors, bootloader.
public static class StatusView
{
    public static UIElement For(DeviceController controller)
    {
        var screen = controller.Screen;
        return screen.Kind switch
        {
            ScreenKind.Loading => Card(null, "Reading mouse settings…", "", busy: true),
            ScreenKind.Disconnected => Card("", "No mouse connected", "Connect a supported Bloody mouse. OpenBlood finds it automatically."),
            ScreenKind.MultipleDevices => Card("", "Multiple mice detected", "Connect one supported mouse at a time."),
            ScreenKind.Detected => Card("", "Cannot open the mouse", screen.Detail.Length > 0 ? screen.Detail
                : "Windows lists the mouse, but OpenBlood cannot open its settings interface. Reconnect the mouse and try again.", TryAgain(controller)),
            ScreenKind.ServiceUnavailable => Card("", "OpenBlood service unavailable", screen.Detail, TryAgain(controller)),
            ScreenKind.Error => Card("", "Unable to read mouse settings", screen.Detail, TryAgain(controller)),
            ScreenKind.Recovery => Recovery(controller),
            ScreenKind.UnknownBootloader => Card("", "Mouse model not identified", screen.Detail),
            _ => new Grid(),
        };
    }

    private static Button TryAgain(DeviceController controller)
    {
        var button = Sheet.Accent("Try again");
        button.IsEnabled = controller.CanRefresh;
        button.Click += (_, _) => controller.Refresh();
        return button;
    }

    private static UIElement Recovery(DeviceController controller)
    {
        if (controller.Writing)
        {
            return Card(null, "Restoring firmware…", "Keep the mouse connected until it restarts.", busy: true);
        }
        var restore = Sheet.Accent("Restore firmware");
        restore.Click += (_, _) => Sheets.Firmware(controller, recovery: true).Show();
        return Card("", "Mouse in bootloader mode",
            "The mouse is waiting for firmware. Restore a verified factory image to use it again.", restore);
    }

    private static UIElement Card(string? glyph, string title, string message, Button? action = null, bool busy = false)
    {
        var panel = new StackPanel { Spacing = 12 };
        if (busy)
        {
            panel.Children.Add(new ProgressRing { IsActive = true, Width = 40, Height = 40, HorizontalAlignment = HorizontalAlignment.Center });
        }
        else if (glyph is not null)
        {
            panel.Children.Add(new Border
            {
                Width = 56,
                Height = 56,
                CornerRadius = new CornerRadius(8),
                HorizontalAlignment = HorizontalAlignment.Center,
                Background = Sheet.Resource<Brush>("AccentFillColorDefaultBrush"),
                Child = new FontIcon { Glyph = glyph, FontSize = 26, Foreground = Sheet.Resource<Brush>("TextOnAccentFillColorPrimaryBrush") },
            });
        }
        var heading = Sheet.Text(title, "SubtitleTextBlockStyle");
        heading.HorizontalAlignment = HorizontalAlignment.Center;
        heading.TextAlignment = TextAlignment.Center;
        panel.Children.Add(heading);
        if (message.Length > 0)
        {
            var text = Sheet.Text(message, secondary: true);
            text.TextAlignment = TextAlignment.Center;
            panel.Children.Add(text);
        }
        if (action is not null)
        {
            action.HorizontalAlignment = HorizontalAlignment.Center;
            action.Margin = new Thickness(0, 4, 0, 0);
            panel.Children.Add(action);
        }
        return new Border
        {
            Style = Sheet.Resource<Style>("CardStyle"),
            Width = 480,
            Padding = new Thickness(32, 28, 32, 28),
            HorizontalAlignment = HorizontalAlignment.Center,
            VerticalAlignment = VerticalAlignment.Center,
            Child = panel,
        };
    }
}
