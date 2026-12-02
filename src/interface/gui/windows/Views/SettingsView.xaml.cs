using System.Globalization;
using Microsoft.UI.Xaml;
using Microsoft.UI.Xaml.Controls;
using Microsoft.UI.Xaml.Automation;
using Microsoft.UI.Xaml.Controls.Primitives;
using Microsoft.UI.Xaml.Media;
using OpenBlood.Model;

namespace OpenBlood.Views;

// Shows the settings of the connected mouse and hands the user's edits to DeviceSettings.
// Update redraws the controls from the model after every change.
public sealed partial class SettingsView : UserControl
{
    private const double WideLayout = 1000;

    private readonly DeviceController _controller;
    private readonly LightingGraph _sparkline = new(LightingGraph.GraphKind.Sparkline) { Height = 26 };
    private readonly LightingGraph _strip = new(LightingGraph.GraphKind.Strip) { Height = 6 };
    private readonly WheelColorRow _wheel;
    // The Effect menu's values by item; null marks a separator.
    private List<string?> _effectValues = [];
    private bool _syncing;

    public SettingsView(DeviceController controller)
    {
        _controller = controller;
        InitializeComponent();

        XSlider.ValueChanged += (_, args) => Edit(settings =>
        {
            var y = settings.CpiLinked ? (int)args.NewValue : settings.Resolution?.SelectedPreset?.Axes?.Y ?? (int)args.NewValue;
            settings.SetSelectedAxes((int)args.NewValue, y);
        });
        YSlider.ValueChanged += (_, args) => Edit(settings =>
        {
            if (settings.Resolution?.SelectedPreset?.Axes is { } axes)
            {
                settings.SetSelectedAxes(axes.X, (int)args.NewValue);
            }
        });
        LinkSwitch.Toggled += (_, _) => Edit(settings => settings.CpiLinked = LinkSwitch.IsOn);
        MakeActiveButton.Click += (_, _) => Edit(settings => settings.MakeActive());
        ProfileBox.SelectionChanged += (_, _) =>
        {
            if (!_syncing && ProfileBox.SelectedIndex >= 0)
            {
                _controller.InspectProfile(ProfileBox.SelectedIndex + 1);
            }
        };
        RateSlider.ValueChanged += (_, args) => Edit(settings => settings.ReportingRate = Pick(settings.Limits.ReportingRates, args.NewValue));
        DelaySlider.ValueChanged += (_, args) => Edit(settings => settings.KeyResponse = Pick(settings.Limits.ButtonDelays, args.NewValue));
        LevelSlider.ValueChanged += (_, args) => Edit(settings => settings.CalibrationLevel = Pick(settings.Limits.CalibrationLevels, args.NewValue));
        BrightnessSlider.ValueChanged += (_, args) => Edit(settings => settings.Brightness = Pick(settings.Limits.BrightnessLevels, args.NewValue));
        CalibrationMode.SelectionChanged += (_, _) => Edit(settings =>
        {
            if (CalibrationMode.SelectedIndex >= 0)
            {
                settings.CalibrationDefault = CalibrationMode.SelectedIndex == 0;
            }
        });
        AutoCalibrateButton.Click += (_, _) => new CalibrationSheet(_controller).Show();
        EffectBox.SelectionChanged += (_, _) => Edit(settings =>
        {
            if (EffectBox.SelectedIndex >= 0 && _effectValues[EffectBox.SelectedIndex] is { } choice && settings.ChooseEffect(choice))
            {
                EditAnimation(settings);
            }
        });
        AnimationPreview.Children.Add(_sparkline);
        AnimationPreview.Children.Add(_strip);
        _wheel = new WheelColorRow(() => _controller.Settings);
        WheelHost.Content = _wheel;
        EditAnimationButton.Click += (_, _) => Edit(EditAnimation);
        InstallAnimationsButton.Click += (_, _) =>
        {
            if (_controller.Screen.FirmwareImages.FirstOrDefault(_controller.IsCurrentImage) is { } current)
            {
                Sheets.Firmware(_controller, recovery: false, current, animations: true).Show();
            }
        };
        SwapCheck.Click += (_, _) => Edit(settings => settings.SwapsButtons = SwapCheck.IsChecked == true);
        RevertButton.Click += (_, _) => _controller.Revert();
        ApplyButton.Click += (_, _) => _controller.Apply();
        SizeChanged += (_, _) => ArrangeCards();
    }

    // The wheel picker of a slot for the sample screens.
    public (FrameworkElement Picker, FrameworkElement Anchor)? WheelSample(int slot) =>
        WheelHost.Visibility == Visibility.Visible ? _wheel.Sample(slot) : null;

    private void Edit(Action<DeviceSettings> change)
    {
        if (!_syncing && _controller.Settings is { } settings)
        {
            change(settings);
        }
    }

    private static int? Pick(int[] values, double index) =>
        values.Length == 0 ? null : values[Math.Clamp((int)Math.Round(index), 0, values.Length - 1)];

    private static string Format(int value) => value.ToString("N0", CultureInfo.CurrentCulture);

    // Below 1000 points the cards stack: Resolution, Buttons, Performance, Lighting.
    private void ArrangeCards()
    {
        var wide = ActualWidth >= WideLayout;
        Cards.ColumnDefinitions.Clear();
        Cards.RowDefinitions.Clear();
        var cards = new[] { ResolutionCard, ButtonsCard, PerformanceCard, LightingCard };
        var columns = wide ? 2 : 1;
        for (var column = 0; column < columns; ++column)
        {
            Cards.ColumnDefinitions.Add(new ColumnDefinition());
        }
        for (var row = 0; row < 4 / columns; ++row)
        {
            Cards.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto });
        }
        for (var index = 0; index < cards.Length; ++index)
        {
            Grid.SetRow(cards[index], index / columns);
            Grid.SetColumn(cards[index], index % columns);
        }
    }

    public void Update()
    {
        if (_controller.Settings is not { } settings)
        {
            return;
        }
        _syncing = true;
        try
        {
            UpdateHeader();
            UpdateResolution(settings);
            UpdateButtons(settings);
            UpdatePerformance(settings);
            UpdateLighting(settings);
            UpdateBar(settings);
            Scroller.IsEnabled = !_controller.BlocksWindow;
        }
        finally
        {
            _syncing = false;
        }
    }

    private void UpdateHeader()
    {
        ModelText.Text = $"Bloody {_controller.ModelName}";
        FirmwareText.Text = $"Firmware {_controller.FirmwareVersion}";
        var mode = DeviceController.ModeTitle(_controller.Mode);
        var canSwitch = _controller.CanSwitchFirmware;
        ModeButton.Visibility = canSwitch ? Visibility.Visible : Visibility.Collapsed;
        ModeText.Visibility = canSwitch ? Visibility.Collapsed : Visibility.Visible;
        ModeButton.Content = mode;
        ModeText.Text = mode;
        ModeButton.IsEnabled = !_controller.Busy;
        ModeMenu.Items.Clear();
        foreach (var image in _controller.Screen.FirmwareImages)
        {
            var item = new ToggleMenuFlyoutItem
            {
                Text = DeviceController.ModeTitle(image.Mode),
                IsChecked = _controller.IsCurrentImage(image),
                IsEnabled = !_controller.IsCurrentImage(image),
            };
            item.Click += (_, _) => Sheets.Firmware(_controller, recovery: false, image, animations: _controller.Settings?.HasAnimations == true).Show();
            ModeMenu.Items.Add(item);
        }
        RefreshItem.IsEnabled = _controller.CanRefresh;
        ApplyItem.IsEnabled = _controller.CanApply;
    }

    private void UpdateResolution(DeviceSettings settings)
    {
        ResolutionCard.Visibility = settings.Resolution is null ? Visibility.Collapsed : Visibility.Visible;
        if (settings.Resolution is not { } resolution)
        {
            return;
        }
        ActiveCpiText.Text = settings.ActiveCpiDisplay;
        PresetTiles.Children.Clear();
        PresetTiles.ColumnDefinitions.Clear();
        for (var index = 0; index < resolution.Presets.Count; ++index)
        {
            var preset = resolution.Presets[index];
            PresetTiles.ColumnDefinitions.Add(new ColumnDefinition());
            var tile = PresetTile(preset, preset.Number == resolution.Selected, preset.Number == resolution.SavedActive);
            tile.Click += (_, _) => settings.SelectCpiPreset(preset.Number);
            Grid.SetColumn(tile, index);
            PresetTiles.Children.Add(tile);
        }

        var selected = resolution.SelectedPreset;
        var axes = selected?.Axes;
        var editable = resolution.Writable && axes is not null;
        PresetTitle.Text = $"Preset {resolution.Selected}";
        LinkSwitch.IsOn = settings.CpiLinked;
        LinkSwitch.IsEnabled = editable;
        var limits = settings.Limits;
        foreach (var (slider, low, high, value) in new[] { (XSlider, XMin, XMax, axes?.X), (YSlider, YMin, YMax, axes?.Y) })
        {
            slider.Minimum = limits.CpiMin;
            slider.Maximum = limits.CpiMax;
            slider.StepFrequency = limits.CpiStep;
            slider.Value = value ?? limits.CpiMin;
            slider.IsEnabled = editable;
            low.Text = Format(limits.CpiMin);
            high.Text = Format(limits.CpiMax);
        }
        var linked = settings.CpiLinked;
        XLabel.Text = linked ? "X/Y" : "X";
        foreach (var element in new FrameworkElement[] { YLabel, YMin, YSlider, YMax })
        {
            element.Visibility = linked ? Visibility.Collapsed : Visibility.Visible;
        }
        SelectedCpiText.Text = selected is null ? "—" : $"{selected.Display} CPI";
        var active = resolution.SelectedIsActive;
        ActiveLabel.Visibility = active ? Visibility.Visible : Visibility.Collapsed;
        MakeActiveButton.Visibility = active ? Visibility.Collapsed : Visibility.Visible;
        MakeActiveButton.IsEnabled = resolution.CanMakeActive;
    }

    // The edited preset gets a red outline and tint; a dot marks the preset the mouse uses now.
    private static Button PresetTile(CpiPreset preset, bool selected, bool active)
    {
        var title = new StackPanel { Orientation = Orientation.Horizontal, Spacing = 4, HorizontalAlignment = HorizontalAlignment.Center };
        title.Children.Add(new TextBlock { Text = $"Preset {preset.Number}", Style = Sheet.Resource<Style>("CaptionTextBlockStyle") });
        if (active)
        {
            title.Children.Add(new InfoBadge { Style = Sheet.Resource<Style>("AttentionDotInfoBadgeStyle"), VerticalAlignment = VerticalAlignment.Center, Width = 6, Height = 6 });
        }
        var tile = new Button
        {
            HorizontalAlignment = HorizontalAlignment.Stretch,
            Padding = new Thickness(4, 6, 4, 6),
            BorderThickness = new Thickness(selected ? 2 : 1),
            BorderBrush = Sheet.Resource<Brush>(selected ? "AccentTextFillColorPrimaryBrush" : "ControlElevationBorderBrush"),
            Background = Sheet.Resource<Brush>(selected ? "SelectedPresetBrush" : "ControlFillColorDefaultBrush"),
            Opacity = preset.Enabled == false ? 0.5 : 1,
            Content = new StackPanel
            {
                Children =
                {
                    title,
                    new TextBlock { Text = preset.Display, Style = Sheet.Resource<Style>("BodyStrongTextBlockStyle"), HorizontalAlignment = HorizontalAlignment.Center },
                },
            },
        };
        AutomationProperties.SetName(tile, $"Preset {preset.Number}, {preset.Display} CPI{(active ? ", active" : "")}");
        return tile;
    }

    private void UpdateButtons(DeviceSettings settings)
    {
        var clicks = _controller.Mode == "click";
        ProfileBox.Visibility = settings.UsesButtonProfiles ? Visibility.Visible : Visibility.Collapsed;
        SwapCheck.Visibility = clicks ? Visibility.Visible : Visibility.Collapsed;
        SwapCheck.IsChecked = settings.SwapsButtons;
        var profiles = Math.Max(1, settings.EnabledButtonProfiles);
        if (ProfileBox.Items.Count != profiles)
        {
            ProfileBox.Items.Clear();
            for (var profile = 1; profile <= profiles; ++profile)
            {
                ProfileBox.Items.Add($"Profile {profile}");
            }
        }
        ProfileBox.SelectedIndex = settings.ButtonProfile - 1;
        ProfileBox.IsEnabled = !_controller.Busy || _controller.Operation == Operation.Apply;

        ButtonRows.Children.Clear();
        ButtonRows.RowDefinitions.Clear();
        var inputs = ButtonCatalog.Inputs;
        var rows = (inputs.Length + 1) / 2;
        for (var row = 0; row < rows; ++row)
        {
            ButtonRows.RowDefinitions.Add(new RowDefinition { Height = new GridLength(34) });
        }
        for (var index = 0; index < inputs.Length; ++index)
        {
            var input = inputs[index];
            var row = index % rows;
            var column = index / rows * 2;
            var label = new TextBlock
            {
                Text = input.Title,
                Style = Sheet.Resource<Style>("BodyTextBlockStyle"),
                Foreground = Sheet.Resource<Brush>("TextFillColorSecondaryBrush"),
                VerticalAlignment = VerticalAlignment.Center,
            };
            Grid.SetRow(label, row);
            Grid.SetColumn(label, column);
            ButtonRows.Children.Add(label);

            var assignment = settings.Assignment(input.Id);
            FrameworkElement value;
            if (clicks && input.Id is "1" or "n" or "3")
            {
                value = ClickControl(settings, input.Id == "n" ? "N" : input.Id);
            }
            else if (settings.CanEdit(input.Id))
            {
                var button = new Button
                {
                    Content = new TextBlock { Text = assignment.Label, TextTrimming = TextTrimming.CharacterEllipsis },
                    HorizontalAlignment = HorizontalAlignment.Stretch,
                    HorizontalContentAlignment = HorizontalAlignment.Left,
                };
                AutomationProperties.SetName(button, $"{input.Title}: {assignment.Label}");
                button.Click += (_, _) => new AssignmentSheet(settings, input.Id).Show();
                value = button;
            }
            else
            {
                value = new TextBlock { Text = assignment.Label, VerticalAlignment = VerticalAlignment.Center, Margin = new Thickness(12, 0, 0, 0) };
            }
            Grid.SetRow(value, row);
            Grid.SetColumn(value, column + 1);
            ButtonRows.Children.Add(value);
        }
    }

    private static void SetSlider(Slider slider, int[] values, int? current)
    {
        slider.Minimum = 0;
        slider.Maximum = Math.Max(0, values.Length - 1);
        slider.Value = current is { } value && Array.IndexOf(values, value) is >= 0 and var index ? index : 0;
        slider.IsEnabled = values.Length > 1 && current is not null;
    }

    private void UpdatePerformance(DeviceSettings settings)
    {
        var limits = settings.Limits;
        SetSlider(RateSlider, limits.ReportingRates, settings.ReportingRate);
        RateValue.Text = settings.ReportingRate is { } rate ? $"{Format(rate)} Hz" : "—";
        SetSlider(DelaySlider, limits.ButtonDelays, settings.KeyResponse);
        DelaySlider.IsEnabled &= settings.EditableButtons;
        DelayValue.Text = settings.KeyResponse is { } delay ? $"{delay} ms" : "—";

        var manual = !settings.CalibrationDefault;
        CalibrationMode.SelectedIndex = manual ? 1 : 0;
        CalibrationMode.IsEnabled = settings.ResolutionWritable;
        // Auto calibrate measures a manual level, so it appears with the level slider.
        AutoCalibrateButton.Visibility = manual ? Visibility.Visible : Visibility.Collapsed;
        AutoCalibrateButton.IsEnabled = settings.ResolutionWritable && !_controller.Busy;
        foreach (var element in new FrameworkElement[] { LevelLabel, LevelSlider, LevelValue })
        {
            element.Visibility = manual ? Visibility.Visible : Visibility.Collapsed;
        }
        DefaultNote.Visibility = manual ? Visibility.Collapsed : Visibility.Visible;
        SetSlider(LevelSlider, limits.CalibrationLevels, settings.CalibrationLevel);
        LevelSlider.IsEnabled &= settings.ResolutionWritable;
        LevelValue.Text = settings.CalibrationLevel?.ToString(CultureInfo.CurrentCulture) ?? "—";
    }

    private void UpdateLighting(DeviceSettings settings)
    {
        var choices = settings.EffectChoices();
        if (!choices.Select(choice => choice.Value).SequenceEqual(_effectValues))
        {
            EffectBox.Items.Clear();
            foreach (var (title, value) in choices)
            {
                EffectBox.Items.Add(value is null
                    ? new ComboBoxItem { IsEnabled = false, Height = 9, MinHeight = 9, Padding = new Thickness(0), Content = new Microsoft.UI.Xaml.Shapes.Rectangle { Height = 1, Width = 400, Fill = (Brush)Application.Current.Resources["CardStrokeColorDefaultBrush"] } }
                    : new ComboBoxItem { Content = title });
            }
            _effectValues = choices.Select(choice => choice.Value).ToList();
        }
        EffectBox.SelectedIndex = settings.EffectChoice is { } effect ? _effectValues.IndexOf(effect) : -1;

        var shown = settings.ShownAnimation();
        var hasCurves = shown is not null ? Visibility.Visible : Visibility.Collapsed;
        AnimationLabel.Visibility = hasCurves;
        AnimationPreview.Visibility = hasCurves;
        _sparkline.Animation = shown;
        _strip.Animation = shown;
        EditAnimationButton.Visibility = settings.EditableAnimation ? Visibility.Visible : Visibility.Collapsed;
        EditAnimationButton.IsEnabled = settings.EditableButtons;
        var current = _controller.Screen.FirmwareImages.FirstOrDefault(_controller.IsCurrentImage);
        var wheel = settings.WheelColors is not null ? Visibility.Visible : Visibility.Collapsed;
        WheelLabel.Visibility = wheel;
        WheelHost.Visibility = wheel;
        if (settings.WheelColors is { } wheelColors)
        {
            _wheel.Update(wheelColors, clickMode: _controller.Mode == "click", enabled: !_controller.Busy);
        }
        // The lighting patch, or only its wheel colors when the mouse runs smooth-palette alone.
        var offersAnimations = !settings.HasAnimations && current?.SupportsAnimations == true;
        var offersWheelColors = settings.HasAnimations && settings.WheelColors is null && current?.SupportsWheelColors == true;
        var offers = offersAnimations || offersWheelColors ? Visibility.Visible : Visibility.Collapsed;
        InstallLabel.Text = offersWheelColors ? "Wheel" : "Animations";
        InstallNote.Text = (offersWheelColors ? "Wheel colors"
            : current?.SupportsWheelColors == true ? "Presets, the animation editor, and wheel colors"
            : "Presets and the animation editor") + " need a firmware update, which resets the mouse settings.";
        InstallLabel.Visibility = offers;
        InstallNote.Visibility = offers;
        InstallAnimationsButton.Visibility = offers;
        InstallAnimationsButton.IsEnabled = !_controller.Busy;
        SetSlider(BrightnessSlider, settings.Limits.BrightnessLevels, settings.Brightness);
        BrightnessValue.Text = settings.Brightness?.ToString(CultureInfo.CurrentCulture) ?? "—";
    }

    private void EditAnimation(DeviceSettings settings)
    {
        if (settings.Animation is { } animation)
        {
            new LightingEditorSheet(animation, settings.Limits.LightingCurves, 0, edited => _controller.Settings?.SetAnimation(edited)).Show();
        }
    }

    // 1 always sends a single click. N and 3 send the click series chosen here.
    private FrameworkElement ClickControl(DeviceSettings settings, string input)
    {
        if (input == "1")
        {
            return new TextBlock { Text = "Single click", VerticalAlignment = VerticalAlignment.Center, Margin = new Thickness(12, 0, 0, 0) };
        }
        var current = settings.ClickAction(input);
        string[] choices = DeviceSettings.EditableClickActions.Contains(current) || current.Length == 0
            ? DeviceSettings.EditableClickActions
            : [current, .. DeviceSettings.EditableClickActions];
        var box = new ComboBox { HorizontalAlignment = HorizontalAlignment.Stretch, VerticalAlignment = VerticalAlignment.Center };
        foreach (var choice in choices)
        {
            box.Items.Add(DeviceSettings.ClickActionTitle(choice));
        }
        box.SelectedIndex = Array.IndexOf(choices, current);
        AutomationProperties.SetName(box, $"Action for {input}");
        box.SelectionChanged += (_, _) => Edit(edited =>
        {
            if (box.SelectedIndex >= 0)
            {
                edited.SetClickAction(input, choices[box.SelectedIndex]);
            }
        });
        return box;
    }

    private void UpdateBar(DeviceSettings settings)
    {
        var (busy, text) = _controller.Operation switch
        {
            Operation.Apply => (true, "Writing to the mouse…"),
            Operation.Refresh => (true, "Reading the mouse…"),
            Operation.InspectProfile => (true, "Reading the button profile…"),
            Operation.Calibrate => (true, "Calibrating…"),
            _ => (false, settings.HasChanges ? "Unsaved changes" : ""),
        };
        StatusRing.IsActive = busy;
        StatusRing.Visibility = busy ? Visibility.Visible : Visibility.Collapsed;
        StatusDot.Visibility = !busy && settings.HasChanges ? Visibility.Visible : Visibility.Collapsed;
        StatusText.Text = text;
        RevertButton.IsEnabled = settings.HasChanges;
        ApplyButton.IsEnabled = _controller.CanApply;
    }

    private void OnRefresh(object sender, RoutedEventArgs args) => _controller.Refresh();

    private void OnApply(object sender, RoutedEventArgs args) => _controller.Apply();

    private void OnAbout(object sender, RoutedEventArgs args) => Sheets.About().Show();
}
