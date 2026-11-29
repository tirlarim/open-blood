using Microsoft.UI.Input;
using Microsoft.UI.Xaml;
using Microsoft.UI.Xaml.Automation;
using Microsoft.UI.Xaml.Controls;
using Microsoft.UI.Xaml.Controls.Primitives;
using Microsoft.UI.Xaml.Input;
using Microsoft.UI.Xaml.Media;
using Microsoft.UI.Xaml.Shapes;
using OpenBlood.Model;

namespace OpenBlood.Views;

// Chooses a button action: categories on the left, the category's choices on the right.
public sealed partial class AssignmentSheet : Sheet
{
    private readonly DeviceSettings _settings;
    private readonly string _input;
    private readonly ButtonAssignment _original;
    private readonly ListView _categories = new() { SelectionMode = ListViewSelectionMode.Single, Width = 200 };
    private readonly ContentPresenter _detail = new() { HorizontalContentAlignment = HorizontalAlignment.Stretch };
    private readonly Button _assign = Accent("Assign");
    private readonly Button _restore = Plain("Restore default");
    private ButtonAssignment? _pending;
    private string _category;
    private bool _recording;
    private int _heldModifier;
    private readonly HashSet<int> _modifiersDown = [];
    private TextBlock? _keyText;
    private TextBlock? _feedback;
    private Border? _recorder;
    private readonly List<ToggleButton> _modifierToggles = [];
    private const string DefaultFeedback = "Record a key with its modifiers, or adjust them below.";

    public AssignmentSheet(DeviceSettings settings, string input, string? initialCategory = null)
        : this(settings, input, initialCategory, new Grid())
    {
    }

    private AssignmentSheet(DeviceSettings settings, string input, string? initialCategory, Grid body)
        : base(settings.UsesButtonProfiles
                ? $"Assign {ButtonCatalog.Input(input)?.Title} in profile {settings.ButtonProfile}"
                : $"Assign {ButtonCatalog.Input(input)?.Title}", body, [], [])
    {
        _settings = settings;
        _input = input;
        _original = settings.Assignment(input);
        _pending = _original;
        _category = initialCategory ?? (_original.Kind == AssignmentKind.Stored ? "keyboard" : _original.Category);

        body.Width = 600;
        body.Height = 340;
        body.ColumnSpacing = 16;
        body.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
        body.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
        body.ColumnDefinitions.Add(new ColumnDefinition());
        foreach (var category in ButtonCatalog.InputCategories(input))
        {
            var row = new StackPanel { Orientation = Orientation.Horizontal, Spacing = 12 };
            row.Children.Add(new FontIcon { Glyph = ButtonCatalog.CategoryGlyph(category), FontSize = 16 });
            row.Children.Add(new TextBlock { Text = ButtonCatalog.CategoryTitle(category) });
            _categories.Items.Add(new ListViewItem { Content = row, Tag = category });
        }
        _categories.SelectedIndex = Math.Max(0, Array.IndexOf(ButtonCatalog.InputCategories(input), _category));
        _categories.SelectionChanged += (_, _) =>
        {
            if (_categories.SelectedItem is ListViewItem { Tag: string category } && category != _category)
            {
                Choose(category);
            }
        };
        body.Children.Add(_categories);
        var divider = new Rectangle { Width = 1, Fill = Resource<Brush>("DividerStrokeColorDefaultBrush") };
        Grid.SetColumn(divider, 1);
        body.Children.Add(divider);
        Grid.SetColumn(_detail, 2);
        body.Children.Add(_detail);

        // The footer: Restore default on the left, Cancel and Assign on the right.
        var footer = (Grid)((Grid)Children[0]).Children[1];
        ((StackPanel)footer.Children[0]).Children.Add(_restore);
        var cancel = Plain("Cancel");
        cancel.MinWidth = 96;
        _assign.MinWidth = 96;
        ((StackPanel)footer.Children[1]).Children.Add(cancel);
        ((StackPanel)footer.Children[1]).Children.Add(_assign);
        cancel.Click += (_, _) => Close();
        _assign.Click += (_, _) =>
        {
            if (_pending is { } pending)
            {
                _settings.Assign(_input, pending);
            }
            Close();
        };
        _restore.Click += (_, _) =>
        {
            var restored = ButtonCatalog.DefaultAssignment(_input);
            _pending = restored;
            _category = restored.Category;
            _categories.SelectedIndex = Math.Max(0, Array.IndexOf(ButtonCatalog.InputCategories(_input), _category));
            ShowCategory();
        };
        ShowCategory();
    }

    private void Choose(string category)
    {
        StopRecording();
        _category = category;
        _pending = category == "none" ? ButtonAssignment.Unassigned : _original.Category == category ? _original : null;
        ShowCategory();
    }

    private void UpdateButtons()
    {
        _assign.IsEnabled = _pending is { } pending && pending != _original && pending.WireAction() is not null ||
            _pending?.Kind == AssignmentKind.ProfileCycle && _original.Kind != AssignmentKind.ProfileCycle;
        _restore.IsEnabled = _pending != ButtonCatalog.DefaultAssignment(_input);
        CanCancel = !_recording;
        if (_keyText is not null)
        {
            _keyText.Text = _recording ? "Press a key or shortcut…" : _pending?.Kind == AssignmentKind.Keyboard ? _pending.Label : "Record a key or shortcut";
        }
        // The toggles change the modifiers of the recorded key. A modifier key is assigned alone.
        var keyboard = _pending?.Kind == AssignmentKind.Keyboard ? _pending : null;
        foreach (var toggle in _modifierToggles)
        {
            toggle.IsChecked = keyboard is not null && (keyboard.Modifiers & (int)toggle.Tag) != 0;
            toggle.IsEnabled = !_recording && keyboard is not null && !KeyCodes.IsModifier(keyboard.Usage);
        }
    }

    private void ShowCategory()
    {
        _detail.Content = _category switch
        {
            "keyboard" => KeyboardPanel(),
            "none" => new StackPanel
            {
                Spacing = 6,
                Children = { Text("No action", "BodyStrongTextBlockStyle"), Text("This input will do nothing.", secondary: true) },
            },
            _ => CommandList(),
        };
        UpdateButtons();
    }

    private UIElement CommandList()
    {
        var list = new ListView { SelectionMode = ListViewSelectionMode.Single };
        var commands = ButtonCatalog.CategoryCommands(_input, _category, allowsProfileCycle: _settings.UsesButtonProfiles);
        foreach (var command in commands)
        {
            var row = new StackPanel { Orientation = Orientation.Horizontal, Spacing = 12 };
            row.Children.Add(new FontIcon { Glyph = Glyph(command), FontSize = 16 });
            row.Children.Add(new TextBlock { Text = command.EditorLabel });
            list.Items.Add(new ListViewItem { Content = row });
        }
        list.SelectedIndex = Array.FindIndex(commands, command => _pending == ButtonAssignment.FromCommand(command));
        list.SelectionChanged += (_, _) =>
        {
            if (list.SelectedIndex >= 0)
            {
                _pending = ButtonAssignment.FromCommand(commands[list.SelectedIndex]);
                UpdateButtons();
            }
        };
        return list;
    }

    private static string Glyph(ButtonCommand command) => command.Id switch
    {
        "cycle-button-presets" => "",
        "back" or "browser-back" => "",
        "forward" or "browser-forward" => "",
        "scroll-up" or "volume-up" => command.Id == "scroll-up" ? "" : "",
        "scroll-down" or "volume-down" => command.Id == "scroll-down" ? "" : "",
        "up" => "",
        "down" => "",
        "mute" => "",
        "play-pause" => "",
        _ => ButtonCatalog.CategoryGlyph(command.Category),
    };

    private UIElement KeyboardPanel()
    {
        _keyText = new TextBlock { Style = Resource<Style>("SubtitleTextBlockStyle"), VerticalAlignment = VerticalAlignment.Center };
        var hint = new TextBlock { Text = "Click to record", VerticalAlignment = VerticalAlignment.Center, Foreground = Resource<Brush>("TextFillColorSecondaryBrush") };
        var row = new Grid { ColumnSpacing = 12 };
        row.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
        row.ColumnDefinitions.Add(new ColumnDefinition());
        row.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
        row.Children.Add(new FontIcon { Glyph = "", FontSize = 18, Foreground = Resource<Brush>("AccentTextFillColorPrimaryBrush") });
        Grid.SetColumn(_keyText, 1);
        row.Children.Add(_keyText);
        Grid.SetColumn(hint, 2);
        row.Children.Add(hint);
        _recorder = new Border
        {
            Padding = new Thickness(14, 10, 14, 10),
            CornerRadius = new CornerRadius(6),
            Background = Resource<Brush>("ControlFillColorDefaultBrush"),
            BorderBrush = Resource<Brush>("ControlElevationBorderBrush"),
            BorderThickness = new Thickness(1),
            Child = row,
        };
        var recorder = new Button
        {
            Content = _recorder,
            Padding = new Thickness(0),
            HorizontalAlignment = HorizontalAlignment.Stretch,
            HorizontalContentAlignment = HorizontalAlignment.Stretch,
            Background = new SolidColorBrush(Microsoft.UI.Colors.Transparent),
            BorderThickness = new Thickness(0),
        };
        AutomationProperties.SetName(recorder, "Record a key or shortcut");
        recorder.Click += (_, _) =>
        {
            if (_recording)
            {
                StopRecording();
            }
            else
            {
                StartRecording();
            }
            hint.Text = _recording ? "Click to stop" : "Click to record";
        };
        recorder.PreviewKeyDown += OnKeyDown;
        recorder.PreviewKeyUp += OnKeyUp;
        recorder.LostFocus += (_, _) => StopRecording();

        _feedback = Text(DefaultFeedback, secondary: true);
        _modifierToggles.Clear();
        var modifiers = new StackPanel { Orientation = Orientation.Horizontal, Spacing = 6 };
        foreach (var (bit, title) in KeyCodes.ModifierChoices)
        {
            var toggle = new ToggleButton { Content = title, Tag = bit, MinWidth = 56 };
            // Click, unlike Checked, fires only for the user, not when UpdateButtons sets the state.
            toggle.Click += (_, _) =>
            {
                if (_pending is { Kind: AssignmentKind.Keyboard } pending)
                {
                    var bits = toggle.IsChecked == true ? pending.Modifiers | bit : pending.Modifiers & ~bit;
                    _pending = ButtonAssignment.Keyboard(pending.Usage, bits);
                }
                UpdateButtons();
            };
            _modifierToggles.Add(toggle);
            modifiers.Children.Add(toggle);
        }
        var special = new DropDownButton { Content = "Special keys" };
        var menu = new MenuFlyout();
        foreach (var usage in KeyCodes.SpecialKeys)
        {
            var item = new MenuFlyoutItem { Text = KeyCodes.Label(usage) };
            item.Click += (_, _) =>
            {
                // A special key keeps the chosen modifiers unless it is a modifier itself.
                var kept = _pending?.Kind == AssignmentKind.Keyboard && !KeyCodes.IsModifier(usage) ? _pending.Modifiers : 0;
                _pending = ButtonAssignment.Keyboard(usage, kept);
                UpdateButtons();
            };
            menu.Items.Add(item);
        }
        special.Flyout = menu;
        var modifierGroup = new StackPanel { Spacing = 6, Children = { Text("Modifiers", "CaptionTextBlockStyle", secondary: true), modifiers } };
        return new StackPanel
        {
            Spacing = 12,
            Children = { Text("Keyboard", "BodyStrongTextBlockStyle"), recorder, _feedback, modifierGroup, special },
        };
    }

    private void StartRecording()
    {
        _recording = true;
        _heldModifier = 0;
        _modifiersDown.Clear();
        if (_recorder is not null)
        {
            _recorder.BorderBrush = Resource<Brush>("AccentFillColorDefaultBrush");
        }
        UpdateButtons();
    }

    private void StopRecording()
    {
        _recording = false;
        if (_recorder is not null)
        {
            _recorder.BorderBrush = Resource<Brush>("ControlElevationBorderBrush");
        }
        UpdateButtons();
    }

    private void Record(int usage, int modifiers = 0)
    {
        _pending = ButtonAssignment.Keyboard(usage, modifiers);
        StopRecording();
        SetFeedback(null);
    }

    private void SetFeedback(string? message)
    {
        if (_feedback is null)
        {
            return;
        }
        _feedback.Text = message ?? DefaultFeedback;
        _feedback.Foreground = Resource<Brush>(message is null ? "TextFillColorSecondaryBrush" : "AccentTextFillColorPrimaryBrush");
    }

    // The mouse sends the physical key, so the usage comes from the scan code.
    private void OnKeyDown(object sender, KeyRoutedEventArgs args)
    {
        if (!_recording)
        {
            return;
        }
        args.Handled = true;
        if (args.KeyStatus.WasKeyDown)
        {
            return;
        }
        var usage = args.Key == Windows.System.VirtualKey.Pause ? 0x48 : KeyCodes.UsageForScanCode(args.KeyStatus.ScanCode, args.KeyStatus.IsExtendedKey);
        if (KeyCodes.IsModifier(usage))
        {
            // A modifier alone is recorded when it is released without another key.
            _modifiersDown.Add(usage);
            _heldModifier = _heldModifier == 0 ? usage : -1;
            return;
        }
        _heldModifier = -1;
        if (usage == 0)
        {
            SetFeedback("The mouse cannot send this key. Try another key or choose Special keys.");
            return;
        }
        Record(usage, _modifiersDown.Aggregate(0, (bits, modifier) => bits | KeyCodes.ModifierBit(modifier)));
    }

    private void OnKeyUp(object sender, KeyRoutedEventArgs args)
    {
        if (!_recording)
        {
            return;
        }
        args.Handled = true;
        var usage = KeyCodes.UsageForScanCode(args.KeyStatus.ScanCode, args.KeyStatus.IsExtendedKey);
        if (KeyCodes.IsModifier(usage))
        {
            _modifiersDown.Remove(usage);
            if (usage == _heldModifier)
            {
                Record(usage);
                return;
            }
        }
        if (_modifiersDown.Count == 0)
        {
            _heldModifier = 0;
        }
    }
}
