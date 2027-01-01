// SPDX-License-Identifier: GPL-2.0-or-later
// Read-only audit for single-interface, little-endian USBPcap pcapng files.
import { readFileSync, readdirSync } from 'node:fs';
import { join } from 'node:path';
import assert from 'node:assert/strict';

function* packets(bytes) {
    let count = 0, interfaces = 0;
    assert.equal(bytes.readUInt32LE(8), 0x1a2b3c4d);
    for (let offset = 0; offset < bytes.length;) {
        const length = bytes.readUInt32LE(offset + 4);
        assert(length >= 12 && !(length % 4) && offset + length <= bytes.length);
        const block = bytes.subarray(offset, offset + length);
        offset += length;
        assert.equal(block.readUInt32LE(length - 4), length);
        const type = block.readUInt32LE(0);
        if (type === 1) {
            assert.equal(++interfaces, 1);
            assert.equal(block.readUInt16LE(8), 249); // LINKTYPE_USBPCAP
            for (let i = 16; i + 4 <= length - 4;) {
                const code = block.readUInt16LE(i);
                const size = block.readUInt16LE(i + 2);
                if (!code) break;
                if (code === 9) assert.equal(block[i + 4], 6); // microseconds
                i += 4 + ((size + 3) & ~3);
            }
        }
        if (type !== 6) continue;
        assert.equal(interfaces, 1);
        assert.equal(block.readUInt32LE(8), 0);
        const size = block.readUInt32LE(20);
        assert(size >= 27 && size <= length - 32);
        const p = block.subarray(28, 28 + size);
        const header = p.readUInt16LE(0);
        assert(header >= 27 && header <= p.length);
        yield {
            number: ++count,
            time: block.readUInt32LE(12) * 2 ** 32 + block.readUInt32LE(16),
            address: p.readUInt16LE(17) + '/' + p.readUInt16LE(19),
            irp: p.readBigUInt64LE(2), status: p.readUInt32LE(10),
            completion: Boolean(p[16] & 1), endpoint: p[21], transfer: p[22],
            stage: p[27], data: p.subarray(header)
        };
    }
}

function analyze(path) {
    const all = [...packets(readFileSync(path))];
    const devices = all.filter(p => p.completion && p.transfer === 2 &&
        p.data.length === 18 && p.data.readUInt16LE(0) === 0x0112 &&
        p.data.readUInt16LE(8) === 0x1038 && [0x1a00, 0x1a05].includes(p.data.readUInt16LE(10)));
    assert.equal(devices.length, 1, 'Expected one Arena USB device descriptor');
    const device = devices[0];
    const pending = new Set(), frames = [], other = [];
    const usb = all.filter(p => p.address === device.address);
    for (const p of usb) {
        if (p.completion) {
            if (pending.delete(p.irp)) {
                assert.equal(p.status, 0);
                assert.equal(p.stage, 3);
            }
            continue;
        }
        if (p.transfer !== 2 || p.endpoint !== 0 || p.stage !== 0 ||
            p.data.subarray(0, 8).toString('hex') !== '2109060204004000') {
            other.push([p.number, p.data.subarray(0, 8).toString('hex')]);
            continue;
        }
        assert(!pending.has(p.irp));
        pending.add(p.irp);
        const frame = p.data.subarray(8);
        assert.equal(frame.length, 64);
        assert.equal(frame[0], 6);
        const live = frame[1] === 0xa7;
        assert(live || frame[1] === 0xa1);
        assert.equal(frame[live ? 2 : 26], 15);
        assert(frame.subarray(live ? 15 : 27).every(b => b === 0));
        frames.push({ number: p.number, time: p.time, hex: frame.toString('hex', 0, live ? 15 : 27) });
    }
    assert.equal(pending.size, 0);
    const intervals = frames.slice(1).map((f, i) => f.time - frames[i].time).sort((a,b) => a-b);
    const first = frames[0];
    return { path, pid: device.data.readUInt16LE(10).toString(16), packets: all.length,
        otherSubmissions: other, successfulReports: frames.length,
        commands: [...new Set(frames.map(f => f.hex.slice(2, 4)))],
        unique: new Set(frames.map(f => f.hex)).size, firstPacket: first?.number,
        firstReport: first?.hex,
        medianGapMs: intervals.length ? intervals[intervals.length >> 1] / 1000 : null,
        streamSeconds: first && (frames.at(-1).time - first.time) / 1e6,
        remainingSeconds: first && (all.at(-1).time - first.time) / 1e6 };
}

const dir = process.argv[2] ?? 'captures';
const files = readdirSync(dir).filter(name => name.endsWith('.pcapng')).sort();
assert(files.length > 0, 'No captures found');
for (const name of files) console.log(JSON.stringify(analyze(join(dir, name))));
