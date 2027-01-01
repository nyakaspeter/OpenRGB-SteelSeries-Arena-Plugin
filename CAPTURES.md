# SteelSeries Arena USB capture analysis

All eight supplied traces contain one SteelSeries Arena device descriptor each. The model comes from the descriptor, not the filename. USBPcap includes unrelated device traffic, especially the repeated 642-byte reports to product 1610 in the Arena 9 recordings. Those reports do not target the speakers.

## Findings

Both models use interface 4. In all 2,164 successful lighting transfers the USB setup bytes are `21 09 06 02 04 00 40 00`. This is a HID class SET_REPORT control request to endpoint zero, Output type 2, report ID 6, length 64 including the ID. Both interface 4 descriptors list interrupt IN endpoint 88 and no interrupt OUT. The USB configuration descriptors do not establish the HID usage page.

### Arena 7, VID 1038 PID 1A00

[OpenRGB issue 6223](https://gitlab.com/CalcProgrammer1/OpenRGB/-/issues/6223) supplied arena7.pcapng. USB address 2 received 2,157 A7 frames over 127.580 seconds, with 1,804 distinct payloads and a median interval of 58.358 ms (about 17 updates per second in this recording). This is an observed rate, not a device limit.

Packet 26 begins `06 A7 0F 8C 5C FF 8C 5C FF DC E6 23 DC E6 23`. All frames have the three-byte prefix, four RGB triplets and 49 zero bytes. This shows live streaming. It does not show a save operation, and no A1 frame appears in this recording. Community sources disagree about the A7 physical order. The existing Arena 7 plugin's A1 order was independently confirmed with red, green, blue and white on real speakers.

### Arena 9, VID 1038 PID 1A05

[OpenRGB issue 4587](https://gitlab.com/CalcProgrammer1/OpenRGB/-/issues/4587) supplied the remaining files. Each contains exactly one Arena lighting transfer at USB address 13. Each report is `06 A1`, four identical six-byte blocks, `0F` at offset 26, then 37 zero bytes. All values in the block column are hexadecimal.

| Capture (.pcapng) | Packet | Repeated block | Time remaining after command |
| --- | ---: | --- | ---: |
| red | 1893 | FF 0E 0A 01 03 0A | 1.66 s |
| green | 2023 | 0A FF 0A 01 03 0A | 1.49 s |
| blue | 1735 | 00 1B EA 01 03 0A | 1.85 s |
| breathe_green | 1645 | 0A FF 0A 02 03 0A | 1.14 s |
| breathe_white | 2131 | FF FF FF 02 03 0A | 1.48 s |
| color_shift | 1261 | FF FF FF 03 03 0A | 1.33 s |
| audiovisulasier | 2185 | FF FF FF 04 03 0A | 2.03 s |

Green versus breathe_green isolates the fourth block byte. The three white recordings independently vary only that byte. The likely mode mapping is 01 static, 02 breathing, 03 color shift and 04 audio visualization. A single command for each is evidence for device-side effects. No visual result or long-running behavior is recorded. The constant 03 has unknown semantics. The final 0A is consistent with brightness 10. These captures cannot establish per-zone order, support for mixed effects, or the same mode values on Arena 7.

### Persistence

No separate save transaction appears in the original eight community traces. Other host submissions to the speakers are standard USB descriptor/configuration requests and, on Arena 7, SET_INTERFACE. A1 might commit settings implicitly, or saving could require a different operation outside the capture window. There is no power-cycle or readback evidence. [SteelSeries](https://support.steelseries.com/hc/en-us/articles/8494629661965-Does-the-Arena-7-and-Arena-9-have-onboard-memory) documents onboard Engine lighting settings but gives no wire protocol for saving them.

A GG-free test would apply a distinctive static pattern, stop all lighting software, disconnect USB data, fully power-cycle the speakers and observe them before any host can reapply colors. Compare with the previous power-on state and repeat with a second pattern. That tests persistence for the specific model, firmware and command used. Quitting the host alone cannot establish nonvolatile storage.

### Implementation decision

The Arena 7 DLL retains its verified A1 encoding. The experimental Arena 9 DLL sends A7 for live lighting using the shared implementation documented in [FoxDen](https://github.com/AallynReed/FoxDen/blob/main/crates/foxden-xpack/src/groups/lights_c/steelseries.rs) and [PadForge](https://github.com/hifihedgehog/PadForge/blob/main/PadForge.App/Common/Input/Peripherals/SteelSeriesDirectProtocol.cs). Those are external implementation references, not an Arena 9 hardware test. This avoids continuously sending potential settings writes on the untested model. The seven Arena 9 captures only contain A1. No new firmware mode or save operation is enabled.

## Reproduce

Run `node tools/analyze.mjs captures` with Node 20 or newer. It reads the supplied little-endian single-interface USBPcap files, filters by USB bus and address from the device descriptor, checks the report shape and pairs submissions with successful completions using the outstanding IRP ID. Each line is a JSON summary. No USB device is opened. Raw captures are excluded from source and binary archives.

## Arena 7 Windows GG experiment

The separate local recording in `captures/gg/arena.pcap` contains device and configuration descriptors and 72 successful HID SET_REPORT transfers on interface 4. The recorder excluded audio and interrupt IN traffic. USB completion status cannot establish whether the firmware persisted a setting. Run `node captures/gg/decode.mjs` locally to check the recording and rebuild the action captures and `decoded.tsv`. Each zone column lists RGB followed by decimal mode/speed byte/brightness. The initial preliminary preview predates this recording and is excluded from decoding.

GG used setup bytes `21 09 06 02 04 00 40 00` and 64-byte output reports throughout. Bytes after the fields below were zero.

* `06 A1` carries four six-byte blocks of R, G, B, mode, speed, brightness followed by `0F`. Individual red, green, blue and white edits confirmed left base, left rear, right base and right rear in order. Even single-zone edits transmitted all four blocks.
* Mode values 0 through 4 correspond to Off, Single color, Breathe, ColorShift and Audio visualizer. Off retained RGB and brightness. GG exposed brightness 1 through 10 and sent those values unchanged.
* Both animations used decimal speed bytes 1, 4, 7, 11, 14, 17, 20, 24, 27 and 30 for UI speeds 1 through 10 respectively.
  The Arena 7 owner observed faster animation at the low end for both modes. OpenRGB maps increasing speed to decreasing bytes. A live A0 query after each of the 20 temporary A1 writes returned the requested mode and byte for every zone. This confirms readback, not animation timing. Static orange was restored without a save.
* `06 8F` takes one index from 0 through 7 for Never, 10 seconds, 1 minute, 5 minutes, 10 minutes, 15 minutes, 30 minutes and 60 minutes respectively.

### Save observations

With Live Preview on, selecting Single color sent A1. Save about six seconds later sent only `06 09` with 62 zero bytes. With Live Preview off, selecting Audio visualizer sent nothing. Save sent A1 and then the same `06 09` about 60 ms later. Revert and turning preview off restored prior values before sending `06 09`, followed by one or more `06 10` reports. Neither explicit Save produced `06 10`. Its role remains unknown.

With GG and OpenRGB closed, A1 alone had previously lost white after USB reconnect. Sending all-white A1 at brightness 10 followed by 06 09 after 60 ms kept white across a USB disconnect and reconnect, confirmed by the owner. This supports using 06 09 to commit Arena 7 lighting. A full mains power loss and independent timeout persistence remain untested. The v0.3.0 production plugin also issued one accepted save on the real device for four #8C4600 zones. These findings do not establish Arena 9 save or timeout behavior.

### GG startup and timeout readback

The local trace in `captures/gg-start/arena.pcap` includes interface 4 control transfers and interrupt IN on endpoint 0x88. At startup GG sent a zero-padded 64-byte `06 A0` output report. The matching 64-byte interrupt reply contained four RGB/mode/speed/brightness blocks at offsets 2, 8, 14 and 20 followed by zeros. GG then sent A1 with matching blocks, 8F with index 1 (10 seconds), and other settings before 09. The 06 10 replies contained version strings.

A separate comparison in the same trace repeated A0 before and after sending timeout index 6 (30 minutes), then again after restoring index 1. All three responses were byte-identical. No Save was issued during that comparison. This rules out using that reply to detect live timeout changes in this test. No dedicated timeout query was observed. It does not rule out an undiscovered command or a distinction between saved and live state.

### Arena 7 sound presets and GG startup

In the local trace `captures/gg-eq/arena.pcap`, GG selected Flat, Bass Boost, Smiley, Excite, Focus and Custom with `06 2E nn` (indices 0 through 5 respectively). Slider edits sent `06 33` followed by ten bytes for 32, 64, 125, 250, 500, 1000, 2000, 4000, 8000 and 16000 Hz. Each byte is 20 + twice the gain in dB, from 0 to 40. Both reports use zero padding to 64 bytes.

For `captures/gg-eq-start/arena.pcap`, GG had Flat saved. With GG closed, the production plugin sent Custom and `06 33 10 14 14 14 13 14 14 14 14 11` without committing. On restart GG received version strings (10) and the four orange lighting blocks (A0). It sent timeout index 1, Flat, orange lighting, ten 0x14 gains and Save (09). No reply carried the temporary curve. This test distinguishes GG restoring Flat from adopting the live EQ. It does not establish whether a separate query exists for saved EQ.
