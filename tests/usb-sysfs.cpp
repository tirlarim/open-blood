#include <gtest/gtest.h>

import std;
import foundation;
import ob;

namespace ob {
namespace {

#if defined(__linux__)
TEST(UsbSysfs, EncodesTheBusAndPortsLikeAMacLocationId) {
  EXPECT_EQ(usbLocationId("1-2"), 0x01200000u);
  EXPECT_EQ(usbLocationId("3-1.4"), 0x03140000u);
  EXPECT_EQ(usbLocationId("20-1.2.3.4.5.6"), 0x14123456u);
}

TEST(UsbSysfs, RejectsNamesWithoutAPortLocation) {
  EXPECT_EQ(usbLocationId("usb1"), std::nullopt);
  EXPECT_EQ(usbLocationId("1-2:1.0"), std::nullopt);
  EXPECT_EQ(usbLocationId("1-16"), std::nullopt);
  EXPECT_EQ(usbLocationId("1-1.1.1.1.1.1.1"), std::nullopt);
  EXPECT_EQ(usbLocationId("256-1"), std::nullopt);
  EXPECT_EQ(usbLocationId("1-"), std::nullopt);
  EXPECT_EQ(usbLocationId("1-0"), std::nullopt);
}
#endif

}  // namespace
}  // namespace ob
