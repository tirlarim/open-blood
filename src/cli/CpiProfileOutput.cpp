#include "pch.h"
#include "CpiProfileOutput.hpp"
#include "device/CpiProfile.hpp"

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

void appendCpiTable(std::string& output, std::string_view label, const CpiTable& table, const bool showRaw) {
  const auto startupPreset = table.initialPresetIndex + 1;
  if (!showRaw && std::ranges::none_of(table.presets, [](const CpiPreset& preset) { return preset.cpi.has_value(); })) {
    output += fmt::format("{}: {} presets, saved startup preset {} (CPI values unavailable)\n", label, table.presets.size(), startupPreset);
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
        output += fmt::format(" ({} x {} CPI)", *preset.cpi, *preset.cpi);
      }
    } else {
      output += preset.cpi ? fmt::format("{} x {} CPI", *preset.cpi, *preset.cpi) : "CPI unknown";
      if (index == table.initialPresetIndex) {
        output += " (saved startup)";
      }
    }
    output += '\n';
  }
}

}  // namespace

std::string formatSavedCpiProfile(const SavedCpiProfile& profile, const bool showRaw) {
  auto output = fmt::format("{}: {}\n", showRaw ? "Saved profile source" : "Saved CPI profile", profileSourceName(profile.source));
  appendCpiTable(output, "Factory CPI profile", profile.factory, showRaw);
  if (profile.custom) {
    const auto label = profile.source == CpiProfileSource::custom ? "Custom CPI profile (enabled)" : "Custom CPI profile (disabled)";
    appendCpiTable(output, label, *profile.custom, showRaw);
  } else {
    output += "Custom CPI profile: no recognized record\n";
  }
  if (showRaw) {
    output += "Individual preset enable states: unknown\n";
  }
  return output;
}

std::string formatCpiProfileStatus(const CpiProfileStatus& status) {
  if (!status.activePresetIndex) {
    return "Active preset: unavailable\n\n" + formatSavedCpiProfile(status.saved, false);
  }
  const usize index = *status.activePresetIndex;
  auto active = fmt::format("Active preset: {}", index + 1);
  const CpiTable* table = nullptr;
  if (status.saved.source == CpiProfileSource::factory) {
    table = &status.saved.factory;
  } else if (status.saved.source == CpiProfileSource::custom && status.saved.custom) {
    table = &*status.saved.custom;
  }
  if (table && index < table->presets.size()) {
    if (const auto cpi = table->presets[index].cpi) {
      active += fmt::format(" ({} x {} CPI in the saved profile)", *cpi, *cpi);
    }
  }
  return active + "\n\n" + formatSavedCpiProfile(status.saved, false);
}

}  // namespace ob
