// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "Protocol.h"
#include "Model.h"
#include "RGBControllerInterface.h"

namespace arena
{
inline RGBController_Setup Setup(const Model& model, void* owner, void (*update)(void*), void (*indexed)(void*, int))
{
    RGBController_Setup setup{};
    setup.name                  = model.name;
    setup.vendor                = "SteelSeries";
    setup.description           = model.description;
    setup.location              = model.location;
    setup.type                  = DEVICE_TYPE_SPEAKER;
    setup.flags                 = CONTROLLER_FLAG_VIRTUAL;
    setup.object_ptr            = owner;
    setup.DeviceUpdateLEDs      = update;
    setup.DeviceUpdateMode      = update;
    setup.DeviceUpdateZoneLEDs  = indexed;
    setup.DeviceUpdateSingleLED = indexed;
    setup.DeviceUpdateZoneMode  = indexed;

    mode direct;
    direct.name           = "Direct";
    direct.flags          = MODE_FLAG_HAS_PER_LED_COLOR | MODE_FLAG_HAS_BRIGHTNESS;
    direct.color_mode     = MODE_COLORS_PER_LED;
    direct.brightness_max = MaxLevel;
    direct.brightness     = MaxLevel;
    setup.modes.push_back(direct);

    mode off;
    off.name  = "Off";
    off.value = 1;
    off.flags = MODE_FLAG_AUTOMATIC_SAVE;
    setup.modes.push_back(off);

    mode fixed = direct;
    fixed.name = "Static";
    fixed.value = Static;
    fixed.flags |= MODE_FLAG_AUTOMATIC_SAVE;
    fixed.brightness_min = 1;
    setup.modes.push_back(fixed);

    mode breathe = fixed;
    breathe.name = "Breathe";
    breathe.value = Breathe;
    breathe.flags |= MODE_FLAG_HAS_SPEED;
    breathe.speed_min = 1;
    breathe.speed_max = breathe.speed = 10;
    setup.modes.push_back(breathe);

    mode shift = breathe;
    shift.name = "ColorShift";
    shift.value = ColorShift;
    shift.flags = MODE_FLAG_HAS_SPEED | MODE_FLAG_AUTOMATIC_SAVE;
    shift.color_mode = MODE_COLORS_NONE;
    shift.brightness = shift.brightness_min = shift.brightness_max = 0;
    setup.modes.push_back(shift);

    mode audio = off;
    audio.name = "Audio Visualizer";
    audio.value = Visualizer;
    setup.modes.push_back(audio);

    for(const char* label : {"Left speaker base", "Left speaker rear",
                             "Right speaker base", "Right speaker rear"})
    {
        zone z;
        z.name       = label;
        z.type       = ZONE_TYPE_SINGLE;
        z.leds_min   = 1;
        z.leds_max   = 1;
        z.leds_count = 1;
        setup.zones.push_back(z);

        led light;
        light.name  = label;
        light.value = static_cast<unsigned int>(setup.leds.size());
        setup.leds.push_back(light);
    }
    return setup;
}

inline Report ReadFrame(const Model& model, RGBControllerInterface& controller, int active)
{
    Colors colors{};
    for(unsigned int i = 0; i < colors.size(); ++i)
    {
        const RGBColor c = controller.GetColor(i);
        colors[i] = {static_cast<uint8_t>(RGBGetRValue(c)),
                     static_cast<uint8_t>(RGBGetGValue(c)),
                     static_cast<uint8_t>(RGBGetBValue(c))};
    }
    const unsigned int level = active == 0 ? controller.GetModeBrightness(0) : 0;
    if(active == Direct && model.product == Nine.product) return EncodeLive(colors, level);
    if(active < Off || active > Visualizer) return EncodeStatic(colors, level);
    const auto speed = active == Breathe || active == ColorShift ? controller.GetModeSpeed(active) : 10;
    const auto brightness = active == Static || active == Breathe ? controller.GetModeBrightness(active) : 10;
    return Hardware(colors, static_cast<Mode>(active), speed, brightness);
}
}
