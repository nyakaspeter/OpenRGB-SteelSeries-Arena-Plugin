// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

namespace arena
{
constexpr unsigned short Vendor    = 0x1038;
constexpr unsigned short UsagePage = 0xFFC0;

struct Model
{
    unsigned short product;
    const char* name;
    const char* description;
    const char* location;
    const char* test_key;
};

constexpr Model Seven{0x1A00, "SteelSeries Arena 7", "Arena 7 USB speaker lighting",
                      "HID: 1038:1A00 FFC0", "OPENRGB_ARENA7_TEST"};
constexpr Model Nine{0x1A05, "SteelSeries Arena 9", "Arena 9 USB speaker lighting",
                     "HID: 1038:1A05 FFC0", "OPENRGB_ARENA9_TEST"};
}
