// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>

namespace arena
{
constexpr unsigned int   MaxLevel  = 10;

struct Color
{
    uint8_t red, green, blue;
};

using Colors = std::array<Color, 4>;
using Report = std::array<uint8_t, 64>;

// Prismatic and Reflective, ArenaUSBController.swift. Report ID included.
inline Report EncodeStatic(const Colors& colors, unsigned int level)
{
    Report data{};
    data[0]  = 0x06;
    data[1]  = 0xA1;
    data[26] = 0x0F;

    const bool dark = level == 0 || std::all_of(colors.begin(), colors.end(), [](Color c)
    {
        return !(c.red || c.green || c.blue);
    });

    for(size_t i = 0; i < colors.size(); ++i)
    {
        const size_t offset = 2 + 6 * i;
        const Color color   = dark ? Color{} : colors[i];
        data[offset]        = color.red;
        data[offset + 1]    = color.green;
        data[offset + 2]    = color.blue;
        data[offset + 3]    = 0x01;
        data[offset + 4]    = 0x1E;
        data[offset + 5]    = dark ? 0 : static_cast<uint8_t>(std::min(level, MaxLevel));
    }
    return data;
}

// The captured animation byte acts as a delay. OpenRGB speed 10 is fastest.
enum Mode : unsigned int { Direct, Off, Static, Breathe, ColorShift, Visualizer };

inline Report Hardware(const Colors& colors, Mode effect, unsigned int speed, unsigned int brightness)
{
    constexpr uint8_t delays[] = {30, 27, 24, 20, 17, 14, 11, 7, 4, 1};
    const uint8_t delay = (effect == Breathe || effect == ColorShift)
                        ? delays[std::clamp(speed, 1u, 10u) - 1] : 30;
    Report data{6, 0xA1};
    for(size_t i = 0; i < colors.size(); ++i)
    {
        const size_t offset = 2 + i * 6;
        data[offset]     = colors[i].red;
        data[offset + 1] = colors[i].green;
        data[offset + 2] = colors[i].blue;
        data[offset + 3] = static_cast<uint8_t>(effect - Off);
        data[offset + 4] = delay;
        data[offset + 5] = static_cast<uint8_t>(std::clamp(brightness, 1u, MaxLevel));
    }
    data[26] = 15;
    return data;
}

inline Report Timeout(uint8_t index) { return Report{6, 0x8F, index}; }
constexpr Report Save{6, 9};

// GG reports gains in half-dB steps. Zero dB is byte 20.
using Gains = std::array<int, 10>;
constexpr Gains PresetCurves[] = {
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0},          // Flat
    {7, 11, 8, 2, -3, -3, -2, -2, -2, -2},   // Bass Boost
    {6, 7, 3, -3, -8, -8, -5, 3, 6, 8},       // Smiley
    {3, 8, 4, 0, 3, 0, 3, 6, 5, -2},          // Excite
    {-10, -7, -2, -7, -5, 8, 12, 7, -7, 0}   // Focus
};
constexpr int Custom = 5;

inline Report Preset(uint8_t index) { return Report{6, 0x2E, index}; }

inline Report Equalizer(const Gains& gains)
{
    Report data{6, 0x33};
    for(size_t i = 0; i < gains.size(); ++i)
        data[i + 2] = static_cast<uint8_t>(20 + std::clamp(gains[i], -20, 20));
    return data;
}

// Arena live frames have no brightness byte. Scale before packing RGB.
inline Report EncodeLive(const Colors& colors, unsigned int level)
{
    Report data{0x06, 0xA7, 0x0F};
    level = std::min(level, MaxLevel);
    size_t index = 3;
    for(const auto& c : colors)
    {
        for(uint8_t channel : {c.red, c.green, c.blue})
        {
            data[index++] = static_cast<uint8_t>((channel * level + MaxLevel / 2) / MaxLevel);
        }
    }
    return data;
}
}
