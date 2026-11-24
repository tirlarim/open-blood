#include "pch.h"
#include "CpiProfileOutput.hpp"
#include "device/CpiProfile.hpp"
#include <fmt/ranges.h>

namespace ob {
namespace {

std::string_view profileSourceName(const CpiProfileSource source) {
  switch (source) {
    case CpiProfileSource::factory:
      return "factory";
    case CpiProfileSource::custom:
      return "custom";
    case CpiProfileSource::unknown:
      return "unknown";
  }
  return "unknown";
}

void appendCpiTable(
    std::string& output,
    std::string_view label,
    const CpiTable& table,
    const bool showRaw,
    const std::optional<usize> activeIndex) {
  const auto startupPreset = table.initialPresetIndex + 1;
  if (!showRaw && !activeIndex && !table.enabledPresetCount &&
      std::ranges::none_of(table.presets, [](const CpiPreset& preset) { return preset.cpi.has_value(); })) {
    output += fmt::format("{}: {} presets, saved startup preset {}\n", label, table.presets.size(), startupPreset);
    return;
  }

  if (showRaw) {
    output += fmt::format("{} ({} presets, initial preset {})\n", label, table.presets.size(), startupPreset);
  } else {
    output += fmt::format("{}\n", label);
  }

  for (usize index = 0; index < table.presets.size(); ++index) {
    const auto& preset = table.presets[index];
    output += fmt::format("  {}: ", index + 1);
    if (showRaw) {
      output += fmt::format("raw {:04x} {:04x} {:04x}", preset.xWord, preset.yWord, preset.code);
      if (preset.cpi) {
        output += fmt::format(" ({} x {} CPI)", preset.cpi->x, preset.cpi->y);
      }
    } else {
      output += preset.cpi ? fmt::format("{} x {} CPI", preset.cpi->x, preset.cpi->y) : "CPI unknown";
    }

    std::array<std::string_view, 3> labels{};
    usize labelCount = 0;
    if (table.enabledPresetCount) {
      labels[labelCount++] = index < *table.enabledPresetCount ? "enabled" : "disabled";
    }
    if (!showRaw && activeIndex == index) {
      labels[labelCount++] = "active";
    }
    if (!showRaw && index == table.initialPresetIndex) {
      labels[labelCount++] = "saved startup";
    }
    if (labelCount != 0) {
      output += fmt::format(" ({})", fmt::join(std::span{labels}.first(labelCount), ", "));
    }
    output += '\n';
  }
}

std::string formatCpiTables(const SavedCpiProfile& profile, const bool showRaw, const std::optional<usize> activeIndex) {
  std::string output;
  if (showRaw) {
    output = fmt::format("Saved profile source: {}\n", profileSourceName(profile.source));
  }
  appendCpiTable(
      output, "Factory CPI profile", profile.factory, showRaw, profile.source == CpiProfileSource::factory ? activeIndex : std::nullopt);
  if (profile.custom) {
    const auto label = profile.source == CpiProfileSource::custom ? "Custom CPI profile (enabled)" : "Custom CPI profile (disabled)";
    appendCpiTable(output, label, *profile.custom, showRaw, profile.source == CpiProfileSource::custom ? activeIndex : std::nullopt);
  } else {
    output += "Custom CPI profile: no recognized record\n";
  }
  return output;
}

std::optional<usize> tablePresetIndex(const CpiProfileStatus& status) {
  const auto& profile = status.saved;
  const auto index = status.activePresetIndex;
  if (!index) {
    return std::nullopt;
  }
  if (profile.source == CpiProfileSource::factory && *index < profile.factory.presets.size()) {
    return *index;
  }
  if (profile.source == CpiProfileSource::custom && profile.custom && *index < profile.custom->presets.size()) {
    return *index;
  }
  return std::nullopt;
}

}  // namespace

std::string formatRawCpiProfile(const SavedCpiProfile& profile) {
  return formatCpiTables(profile, true, std::nullopt);
}

std::string formatCpiProfileStatus(const CpiProfileStatus& status) {
  if (status.cpiOverride && status.activePresetIndex) {
    return formatCpiTables(status.saved, false, std::nullopt) +
           fmt::format("Temporary CPI override active (selected preset {})\n", *status.activePresetIndex + 1);
  }
  const auto activeIndex = tablePresetIndex(status);
  auto output = formatCpiTables(status.saved, false, activeIndex);
  if (!status.activePresetIndex) {
    output += "Active preset: unavailable\n";
  } else if (!activeIndex) {
    output += fmt::format("Active preset: {} (outside the displayed profile)\n", *status.activePresetIndex + 1);
  }
  return output;
}

}  // namespace ob
