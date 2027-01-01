# SteelSeries Arena

SteelSeries Arena adds the Arena 7 and Arena 9 speakers to OpenRGB. Control four RGB zones, choose onboard lighting effects, adjust the ten-band equalizer and set the lighting timeout over USB. SteelSeries GG is optional.

## Compatibility

- Windows x64 and x86 with [OpenRGB 1.1](https://openrgb.org/releases.html) (8e16de2, Plugin API 5, Qt 6.8.3 MSVC)
- OpenRGB Effects Plugin 1.1 for software effects
- One Arena 7 (1038:1A00) and one Arena 9 (1038:1A05) per installation

The Windows DLL cannot run on Linux, macOS or Qt 5. Other OpenRGB versions are untested.

Arena 9 support has not been tested on physical hardware.

See [capture analysis](CAPTURES.md) for packet evidence, limitations and the onboard memory question.

## Install

1. Choose **Windows-x64-Qt6** for 64-bit OpenRGB or **Windows-x86-Qt6** for 32-bit OpenRGB from the [latest release](https://github.com/nyakaspeter/OpenRGB-SteelSeries-Arena-Plugin/releases/latest). Remove any earlier Arena plugin DLLs before installing the new one.
2. In OpenRGB, open **Settings → Plugins → Install Plugin**, select the downloaded DLL and enable **SteelSeries Arena**. Restart OpenRGB if prompted. The DLL is unsigned.
3. Connect the speakers over USB. No GG, SDK server, extra HID DLL, driver replacement or helper program is required. Close any other app controlling the speaker lights during testing.
4. In **Devices → SteelSeries Arena 7** or **SteelSeries Arena 9**, choose **Direct** and set brightness above zero. Select a zone and apply a color. **Off** blanks all four lights. Switch back to Direct to resume.
5. For Effects, enable the matching [Effects Plugin](https://openrgb.org/plugins.html), select the four Arena zones and start the desired effect. Stop competing effects before manual control. Include the corresponding Arena plugin when saving a startup profile. Its profile data restores mode, brightness and colors even when the profile loads before USB detection.

Disable or remove the plugin from the Plugins page to uninstall. Unloading closes HID without sending a reset. The last lighting state may persist.

## Sound presets and equalizer

Open **Settings → SteelSeries Arena**. The preset starts at **Unchanged** because no EQ readback was observed during GG startup. Opening Settings and loading lighting profiles leave the sound alone. GG can overwrite EQ when it starts.

Flat, Bass Boost, Smiley, Excite and Focus display their curves with the sliders locked. Selecting **Custom** displays a flat curve the first time and enables ten bands from 32 Hz to 16 kHz in 0.5 dB steps from −10 to +10 dB. The page remembers Custom edits while switching presets for the lifetime of the page. EQ is excluded from OpenRGB profiles.

Click **Save** below Lighting timeout to apply only the settings you edited. Neither Equalizer nor Lighting timeout sends a live preview. Hardware lighting modes and profile loads still save automatically and exclude unsubmitted edits. In a hardware mode, allow about a second after clicking Save for the onboard write. In Direct, Save applies EQ temporarily and queues the timeout. The next hardware mode saves both without committing an effect frame.

## Lighting controls

| Mode | Controls | Onboard save |
| --- | --- | --- |
| Direct | Four colors, brightness 0–10 | Never |
| Static | Four colors, brightness 1–10 | Automatic |
| Breathe | Four colors, brightness and speed 1–10 | Automatic |
| ColorShift | Speed 1–10 | Automatic |
| Audio Visualizer | Speaker-driven effect | Automatic |
| Off | All zones dark | Automatic |

For Breathe and ColorShift, speed 1 is slowest and 10 is fastest. The steps can look uneven. To keep the same animation rate in a profile saved with the original reversed slider, set its speed to 11 minus the previous value and save the profile. Static colors are unaffected.

Use **Apply Colors** when OpenRGB enables it. A changed hardware setting previews immediately after OpenRGB applies it. Leave it selected for at least one second before unplugging or switching to Direct. OpenRGB's “Saved To Device” label describes the mode. Look for “Onboard save accepted” in the log to confirm USB completion. A timeout index of -1 means no timeout change. Selecting Direct cancels pending saves, including when Effects or Lights Off takes control. OpenRGB callbacks cannot identify the caller, so any software explicitly editing hardware modes can trigger saves.

**Settings → SteelSeries Arena → Lighting timeout** offers Never, 10 seconds, and 1, 5, 10, 15, 30 or 60 minutes. The virtual controller API strips the device editor configuration flag. The dropdown starts at **Unchanged**. Select a timeout and click **Save** to submit it. The plugin neither reads back the timeout nor stores it in OpenRGB settings. In Direct, a timeout change waits in memory for the next hardware mode selection in this session. This avoids saving an effect frame or a temporary blackout. Timeout is per device and excluded from profiles.

Loading a hardware mode from a profile also saves it onboard, including at startup, on wake and when reloading the same profile. Direct stays temporary. Include the Arena plugin in saved profiles for startup before USB detection. OpenRGB 1.1 skips mode restoration when the mode count changes. Re-save profiles from model-specific plugins with SteelSeries Arena included and the desired mode selected. The shared plugin stores a separate startup record for each model under the SteelSeries Arena key. Saving an OpenRGB profile file alone does not trigger a device write.

## First hardware check

For an optional diagnostic launch, set OPENRGB_ARENA7_TEST=RGBW or OPENRGB_ARENA9_TEST=RGBW only in the environment of the OpenRGB process. On registration, the plugin requests red, green, blue and white at brightness 10 through OpenRGB. The log shows the first accepted output report after opening the device. This confirms Windows accepted the write. Verify the lights visually.

| Test | Expected result |
| --- | --- |
| Direct at brightness 10 | Left base red, left rear green, right base blue and right rear white when set individually in that order |
| Brightness 10 → 1 → 0 → 10 | All zones dim, go dark and return with their colors intact |
| Off → Direct | Dark, then the current Direct colors |
| Effects | Try an audio visualizer, screen sampling and an effect synchronized with another device. Check each single-LED zone individually. |
| Unplug/replug while idle and during an effect | After first detection the controller stays visible. The most recent requested frame returns on reconnect. |
| Sleep/resume, rescan, disable/re-enable, exit | No duplicate controllers or hangs. Check audio and volume during lighting changes separately from USB unplugging. |

Check the OpenRGB log for **[Arena]**. Waiting means no matching interface was found. An open failure means the interface matched but was inaccessible. A SET_REPORT failure includes the HIDAPI error. Report OS, OpenRGB and Effects versions, the log excerpt, zone order and steps to reproduce. OpenRGB 1.1 may log “Device thread still active in base class destructor” on removal. Its virtual controller destructor leaves shutdown to the base destructor, which logs this and joins the thread. API 5 exposes no Shutdown method.

The plugin opens the first matching USB interface 4 on each model. Two sets of the same model are unsupported. A USB device-tree change or Windows resume event triggers a delayed reopen. On Windows, absent models wait for a USB change notification. Previously detected devices retry after five seconds and failed writes after three seconds. A missed Windows notification while idle may defer recovery until the next changed frame. OpenRGB's synchronous HID output call has no plugin-side timeout if a driver hangs.

## How it works

The [OpenRGB 1.1 plugin API](https://gitlab.com/CalcProgrammer1/OpenRGB/-/blob/release_1.1/OpenRGBPluginAPI.cpp) creates and registers a virtual speaker. [RGBController_Virtual](https://gitlab.com/CalcProgrammer1/OpenRGB/-/blob/release_1.1/RGBController/RGBController_Virtual.cpp) forwards updates to plugin callbacks. The host owns the LED buffer. [Effects discovery](https://gitlab.com/OpenRGBDevelopers/OpenRGBEffectsPlugin/-/blob/release_1.1/OpenRGBEffectsPlugin.cpp) checks visibility and the exact mode name Direct. ControllerZone writes colors at each zone offset and [EffectManager](https://gitlab.com/OpenRGBDevelopers/OpenRGBEffectsPlugin/-/blob/release_1.1/EffectManager.cpp) calls UpdateLEDs. No effect-specific capture, audio processing or OpenRGB fork is needed. Effects that require a matrix may not support single LEDs.

One additional worker handles device-list changes and HID I/O. Callbacks wake it to sample the latest colors. It suppresses duplicate frames, caps writes at approximately 60 Hz and sleeps while connected and idle. Device-list notifications can block waiting for the GUI, so registration runs off the GUI thread. Unload services queued calls while joining the worker.

### Protocol and credits

Thanks to [Prismatic for macOS](https://github.com/szamski/Prismatic-for-macOS/blob/0fca6ca37afe0d03c309b92dbf8aad199e27a8d8/prisma-led-macos/ArenaUSBController.swift) and [Reflective](https://github.com/jezzlucena/Reflective/blob/3f800b46ceaab7b5e73a61f3d316a909b0bd20d4/Reflective/ArenaUSBController.swift) for the reverse-engineered Arena protocol. The Arena 7 build uses their HID Output report on USB 1038:1A00, usage page FFC0.

| Byte offsets | Contents |
| --- | --- |
| 0–1 | Report ID 06 and command A1 |
| 2, 8, 14, 20 | Six bytes each, in left base, left rear, right base, right rear order. R G B 01 1E brightness (0–10). |
| 26 | 0F |
| 27–63 | Zero padding |

The 64 bytes include the ID exactly once. [HIDAPI 0.15.0 on Windows](https://github.com/libusb/hidapi/blob/hidapi-0.15.0/windows/hid.c) implements hid_send_output_report via HidD_SetOutputReport (control SET_REPORT), padding to the descriptor's maximum output length if required. hid_write uses WriteFile and may use interrupt OUT. The plugin uses no interrupt fallback or feature reports. It does not stream audio or send volume or firmware commands. Only explicit EQ edits send preset or gain reports. Arena 7 Direct uses black at zero brightness for blackout. Hardware modes use the captured mode and speed bytes in place of 01 and 1E. See [GG packet analysis](CAPTURES.md) for the timeout and save reports.

Arena 9 requires USB interface 4 and usage page FFC0. Its Direct mode uses 06 A7 0F followed by four RGB triplets and zero padding, as implemented for both models by [FoxDen](https://github.com/AallynReed/FoxDen/blob/main/crates/foxden-xpack/src/groups/lights_c/steelseries.rs) and [PadForge](https://github.com/hifihedgehog/PadForge/blob/main/PadForge.App/Common/Input/Peripherals/SteelSeriesDirectProtocol.cs). In Direct, brightness scales the channels in software. Hardware modes use A1. 

## Build and test

Use an x64 MSVC developer command prompt with Desktop development with C++, Windows SDK, Git, PowerShell and Qt 6.8.3 msvc2022_64. CI uses Visual Studio 2022. The release binaries were built with MSVC 14.52. Install a Visual C++ runtime matching the OpenRGB architecture if needed.

```bat
set "PATH=C:\Qt\6.8.3\msvc2022_64\bin;%PATH%"
powershell -NoProfile -File dependencies.ps1
build.cmd
powershell -NoProfile -File package.ps1
```

dependencies.ps1 fetches and verifies the pinned OpenRGB and HIDAPI revisions. Start with a fresh build directory after changing compilers. The production DLL is build/OpenRGBSteelSeriesArena.dll. The distribution is under dist/. Never install TestArena.dll.

build.cmd checks complete report vectors, then loads the production and simulated DLLs with QPluginLoader. Only the simulated plugin is activated. A mock host uses the real upstream RGBController and RGBController_Virtual classes with a fake HID transport to exercise callbacks, frame suppression, failure recovery and teardown. No physical writes occur during tests. GitHub Actions tests both architectures and uploads the DLLs on pushes, pull requests and manual runs.

### Windows x86

Use an **x86 Native Tools** prompt with PowerShell 7 and the same Qt 6.8.3 host tools. From the repository root on main, run the following commands.

```bat
set "PATH=C:\Qt\6.8.3\msvc2022_64\bin;%PATH%"
pwsh -NoProfile -File dependencies.ps1
pwsh -NoProfile -File tools\build-x86.ps1
```

The script verifies the SHA-256 of the official OpenRGB 1.1 Windows 32-bit archive, generates x86 import libraries from its Qt exports and runs the tests with its Qt runtime. It uses the host kit for headers and moc. The output is `build/x86/OpenRGBSteelSeriesArena.dll`.

## License

GPL-2.0-or-later, see LICENSE. OpenRGB source is included under GPL-2.0-or-later. HIDAPI is compiled under its BSD option, see HIDAPI-LICENSE.txt. Qt is dynamically linked and supplied by the host. The bundled nlohmann/json header is MIT licensed.

Copyright (c) 2013-2023 Niels Lohmann

Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the "Software"), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
