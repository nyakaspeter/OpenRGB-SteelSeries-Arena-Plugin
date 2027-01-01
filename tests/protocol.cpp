// SPDX-License-Identifier: GPL-2.0-or-later
#include "Protocol.h"
#include <cassert>
#include <cstdio>

int main()
{
    const arena::Colors colors{{{255,0,1}, {2,255,3}, {4,5,255}, {6,7,8}}};
    const arena::Report expected{
        6, 0xA1, 255,0,1,1,30,7, 2,255,3,1,30,7,
        4,5,255,1,30,7, 6,7,8,1,30,7, 0x0F
    };
    const arena::Report off{
        6, 0xA1, 0,0,0,1,30,0, 0,0,0,1,30,0,
        0,0,0,1,30,0, 0,0,0,1,30,0, 0x0F
    };
    assert(arena::EncodeStatic(colors, 7) == expected);
    assert(arena::EncodeStatic({}, 10) == off);
    assert(arena::EncodeStatic(colors, 0) == off);
    for(unsigned int b = 1; b <= 11; ++b)
    {
        auto frame = expected;
        for(int i : {7, 13, 19, 25}) frame[i] = b > 10 ? 10 : b;
        assert(arena::EncodeStatic(colors, b) == frame);
    }
    // arena7.pcapng, packet 26 (first streamed frame).
    const arena::Colors captured{{{140,92,255},{140,92,255},{220,230,35},{220,230,35}}};
    const arena::Report live{6,0xA7,15,140,92,255,140,92,255,220,230,35,220,230,35};
    const arena::Report half{6,0xA7,15,70,46,128,70,46,128,110,115,18,110,115,18};
    const arena::Report black{6,0xA7,15};
    assert(arena::EncodeLive(captured, 10) == live);
    assert(arena::EncodeLive(captured, 11) == live);
    assert(arena::EncodeLive(captured, 5) == half);
    assert(arena::EncodeLive(captured, 0) == black);
    constexpr int speeds[] = {1,4,7,11,14,17,20,24,27,30};
    for(auto effect : {arena::Off, arena::Static, arena::Breathe, arena::ColorShift, arena::Visualizer})
    {
        for(int i = 0; i < 10; ++i)
        {
            auto frame = expected;
            for(int j : {5,11,17,23})
            {
                frame[j] = effect - 1;
                frame[j+1] = (effect == arena::Breathe || effect == arena::ColorShift) ? speeds[9-i] : 30;
            }
            assert(arena::Hardware(colors, effect, i+1, 7) == frame);
        }
    }
    for(uint8_t i = 0; i < 8; ++i)
    {
        const arena::Report timeout{6,0x8F,i};
        assert(arena::Timeout(i) == timeout);
    }
    const arena::Report save{6,9};
    assert(arena::Save == save);
    for(uint8_t i = 0; i <= 5; ++i)
    {
        const arena::Report preset{6,0x2E,i};
        assert(arena::Preset(i) == preset);
    }
    const arena::Report eq{6,0x33,0,24,16,17,23,16,24,14,23,10};
    assert(arena::Equalizer({-20,4,-4,-3,3,-4,4,-6,3,-10}) == eq);
    assert(arena::Equalizer({-21,21})[2] == 0);
    assert(arena::Equalizer({-21,21})[3] == 40);
    std::puts("Protocol tests passed");
}
