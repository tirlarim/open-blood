module ob;

namespace ob {

std::optional<FlashLayout> layoutForVersion(const FlashLayout& known, const u8 version, const RecordAddresses& reported) {
  auto layout = known;
  layout.firmwareVersion = version;
  layout.recoveryImage.reset();
  layout.cpi = reported.cpi;
  layout.buttons = reported.buttons;
  const auto followsCode = [&](const u16 address, const usize words) {
    return address > kFlashSignatureWord && address + words <= layout.cpi.custom;
  };
  const auto startsEraseBlock = [](const u16 address) { return address % kButtonProfileEraseBlockWords == 0; };
  const bool fits = reported.settings == known.settings && followsCode(layout.cpi.factory, kCpiRecordWords) &&
                    followsCode(layout.buttons.factory, kFactoryButtonProfileReadWords) && startsEraseBlock(layout.cpi.custom) &&
                    startsEraseBlock(layout.buttons.custom) && layout.cpi.custom + kCpiRecordWords <= layout.buttons.custom &&
                    buttonProfileCapacityWords(layout) >= kMinButtonProfileCapacityWords;
  return fits ? std::optional{std::move(layout)} : std::nullopt;
}

}  // namespace ob
