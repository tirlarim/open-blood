using Microsoft.UI;
using Microsoft.UI.Xaml;
using Microsoft.UI.Xaml.Controls;
using Microsoft.UI.Xaml.Controls.Primitives;
using Microsoft.UI.Xaml.Media;

namespace OpenBlood.Views;

// Two or more mutually exclusive options in one rounded control, like Segmented of the
// Windows Community Toolkit. That control depends on the whole Windows App SDK, whose AI
// components alone would add 23 MB to each package, while the app needs only WinUI.
public sealed partial class SegmentedChoice : UserControl
{
    private readonly StackPanel _segments = new() { Orientation = Orientation.Horizontal, Spacing = 2 };
    private int _selectedIndex = -1;

    public SegmentedChoice()
    {
        // The selected segment is a checked toggle button: an accent fill with the white text
        // that App.xaml sets. The others stay transparent until the pointer is over them.
        var clear = new SolidColorBrush(Colors.Transparent);
        foreach (var state in new[] { "", "PointerOver", "Pressed", "Disabled", "Checked", "CheckedPointerOver", "CheckedPressed", "CheckedDisabled" })
        {
            Resources["ToggleButtonBorderBrush" + state] = clear;
        }
        Resources["ToggleButtonBackground"] = clear;
        Resources["ToggleButtonBackgroundDisabled"] = clear;
        Resources["ToggleButtonBackgroundPointerOver"] = Application.Current.Resources["SubtleFillColorSecondaryBrush"];
        Resources["ToggleButtonBackgroundPressed"] = Application.Current.Resources["SubtleFillColorTertiaryBrush"];
        Content = new Border
        {
            Child = _segments,
            Padding = new Thickness(2),
            CornerRadius = new CornerRadius(6),
            BorderThickness = new Thickness(1),
            Background = (Brush)Application.Current.Resources["ControlAltFillColorSecondaryBrush"],
            BorderBrush = (Brush)Application.Current.Resources["ControlStrokeColorDefaultBrush"],
        };
    }

    // Occurs when the user picks another option.
    public event EventHandler? SelectionChanged;

    // The option labels, separated by semicolons.
    public string Options
    {
        get => string.Join(';', _segments.Children.OfType<ToggleButton>().Select(button => button.Content));
        set
        {
            _segments.Children.Clear();
            foreach (var label in value.Split(';'))
            {
                var button = new ToggleButton { Content = label, CornerRadius = new CornerRadius(4), Padding = new Thickness(12, 3, 12, 4) };
                button.Click += (_, _) => Pick(_segments.Children.IndexOf(button));
                _segments.Children.Add(button);
            }
            Show();
        }
    }

    // The index of the selected option, or -1 for none.
    public int SelectedIndex
    {
        get => _selectedIndex;
        set
        {
            _selectedIndex = value;
            Show();
        }
    }

    private void Pick(int index)
    {
        var changed = index != _selectedIndex;
        SelectedIndex = index;
        if (changed)
        {
            SelectionChanged?.Invoke(this, EventArgs.Empty);
        }
    }

    // A click toggles the button, so every click restores the selection.
    private void Show()
    {
        for (var index = 0; index < _segments.Children.Count; index++)
        {
            ((ToggleButton)_segments.Children[index]).IsChecked = index == _selectedIndex;
        }
    }
}
