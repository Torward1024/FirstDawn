"""Render a locally owned DOS driver into a private FirstDawn sound bank."""
import argparse
import bisect
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import wave
from tempfile import TemporaryDirectory


DRIVERS = {"adlib": "ASOUND.CVL", "tandy": "TSOUND.CVL", "roland": "RSOUND.CVL"}
# These scores in the supported revision sustain until another command arrives.
# The other tunes and effects are run to the native channel-stop condition.
SUSTAINED = {3, 5, 6, 7, 8, 10, 11, 12, 15, 16, 17, 18}
VARIANTS = {33: 7, 35: 2}
PIT = 1193182
TICK = 0x4dae


class Driver:
    def __init__(self, device, data):
        from unicorn import Uc, UC_ARCH_X86, UC_HOOK_INSN, UC_HOOK_INTR, UC_MODE_16
        from unicorn import x86_const as x86
        self.registers = x86
        self.device = device
        self.cpu = cpu = Uc(UC_ARCH_X86, UC_MODE_16)
        header = struct.unpack_from("<H", data, 8)[0] * 16
        self.code, self.data = struct.unpack_from("<HH", data, header + 40)
        self.exports = struct.unpack_from("<11H", data, header + 50)
        cpu.mem_map(0, 0x100000)
        cpu.mem_write(0, data[header:])
        cpu.reg_write(x86.UC_X86_REG_SS, 0x7000)
        self.tick = self.address = self.opl_status = self.counter = self.counter_byte = 0
        self.ack = False
        self.events = []
        cpu.hook_add(UC_HOOK_INSN, self.read, None, 1, 0, x86.UC_X86_INS_IN)
        cpu.hook_add(UC_HOOK_INSN, self.write, None, 1, 0, x86.UC_X86_INS_OUT)
        cpu.hook_add(UC_HOOK_INTR, lambda *_: None)
        self.call(0, 0)
        self.initialization = self.events.copy()

    def read(self, cpu, port, size, context):
        if port == 0x388:
            return self.opl_status
        if port == 0x331:
            return 0 if self.ack else 0x80
        if port == 0x330:
            self.ack = False
            return 0xfe
        if port == 0x40:
            value = (self.counter >> self.counter_byte) & 255
            self.counter_byte ^= 8
            return value
        return 0

    def write(self, cpu, port, size, value, context):
        if port == 0x43:
            self.counter = (self.counter - 2048) & 65535
            self.counter_byte = 0
        elif port == 0x331:
            self.ack = True
        elif port == 0x388:
            self.address = value
        elif port == 0x389:
            if self.address == 4:
                self.opl_status = 0xc0 if value == 0x21 else 0
            self.events.append((self.tick, bytes((0x5a, self.address, value))))
        elif port == 0xc0:
            self.events.append((self.tick, bytes((0x50, value))))
        elif port == 0x330:
            self.events.append((self.tick, bytes((value,))))

    def call(self, function, *args):
        cpu = self.cpu
        x86 = self.registers
        cpu.reg_write(x86.UC_X86_REG_CS, self.code)
        cpu.reg_write(x86.UC_X86_REG_SP, 0xc000)
        cpu.mem_write(0x7c000, struct.pack("<" + "H" * (2 + len(args)), 0, 0x9000, *args))
        cpu.emu_start(16 * self.code + self.exports[function], 0x90000, count=2000000)
        if cpu.reg_read(x86.UC_X86_REG_CS) != 0x9000:
            raise ValueError(f"{self.device} driver did not return from export {function}")
        return cpu.reg_read(x86.UC_X86_REG_AX)

    def sequence(self, command, variation):
        for _ in range(variation):
            self.call(1, command, 3)
            self.call(1, 1, 3)
        self.events.clear()
        # Preserve the device initialization (including MT-32 patch uploads) at time zero.
        self.events.extend(self.initialization)
        self.call(1, command, 3)
        # The Tandy timer also services a fifth voice for drums and audience phrases.
        channels, timer, cursor, counters, layout = {
            "adlib": ([0x741c, 0x743a, 0x7458, 0x7476, 0x7494, 0x74b2, 0x74d0, 0x74f0, 0x7510], 0, 14, 22, "<hh"),
            "roland": ([0x7c40, 0x7c62, 0x7c84, 0x7ca6, 0x7cc8, 0x7cea, 0x7d0c, 0x7d2e], 0, 20, 28, "<hh"),
            "tandy": ([0x50, 0x6f, 0x8e, 0xad, 0xcc], 29, 16, 14, "<bb")
        }[self.device]
        offsets = [address - channels[0] for address in channels]
        block = offsets[-1] + max(timer + 1, cursor + 8, counters + struct.calcsize(layout))
        seen = {}
        fast = False
        for tick in range(5 * 60 * 7200):
            self.tick = tick
            if tick % 5 == 0:
                state = self.cpu.mem_read(self.data * 16 + channels[0], block)
                if tick and not any(state[i+timer] for i in offsets):
                    return self.events, tick, None
                if command in SUSTAINED and any(state[i+timer] == 1 for i in offsets):
                    key = []
                    for i in offsets:
                        if state[i+timer]:
                            repeats = struct.unpack_from(layout, state, i + counters)
                            key.append((i, state[i+timer], bytes(state[i+cursor:i+cursor+8]),
                                        *(max(-1, value) for value in repeats)))
                    position = tuple(key)
                    if position in seen:
                        return self.events, tick, seen[position]
                    seen[position] = tick
                divisor = self.call(3)
                if divisor:
                    fast = divisor == 1
            if fast:
                self.call(4)
        raise ValueError(f"{self.device} command {command} did not finish or loop")


def vgm(device, events, end, loop=None):
    data = bytearray()
    cursor = 0
    commands = list(events)
    if loop is not None:
        commands.insert(bisect.bisect_left([tick for tick, _ in commands], loop), (loop, b""))
    loop_offset = None
    for tick, payload in [*commands, (end, b"\x66")]:
        position = tick * 44100 * TICK // (5 * PIT)
        while cursor < position:
            wait = min(position - cursor, 65535)
            data.extend(b"\x61" + struct.pack("<H", wait))
            cursor += wait
        if not payload:
            loop_offset = len(data)
        data.extend(payload)
    header = bytearray(0x100)
    header[:4] = b"Vgm "
    for offset, value in ((4, len(data) + len(header) - 4), (8, 0x151),
                          (0x34, 0x100 - 0x34), (0x18, cursor),
                          (0x0c if device == "tandy" else 0x50, 3579545)):
        struct.pack_into("<I", header, offset, value)
    if loop_offset is not None:
        struct.pack_into("<II", header, 0x1c, 0x100 + loop_offset - 0x1c, cursor - loop * 44100 * TICK // (5 * PIT))
    if device == "tandy":
        struct.pack_into("<HBB", header, 0x28, 0x0022, 16, 0x17)  # NCR 8496, Tandy PSG
    return header + data


def vlq(value):
    out = bytearray((value & 127,))
    while value >= 128:
        value >>= 7
        out.insert(0, 0x80 | (value & 127))
    return out


def midi(events, end):
    # A millisecond per SMF tick. Include all initialization and timbre SysEx.
    track = bytearray(b"\0\xff\x51\x03\x07\xa1\x20")
    cursor = 0
    status = 0
    payload = bytearray()
    for tick, raw in events:
        byte = raw[0]
        if byte >= 0xf8:
            continue
        if byte >= 128 and byte != 0xf7:
            status = byte
            payload.clear()
            continue
        if not status:
            raise ValueError("MPU data without a status byte")
        payload.append(byte)
        if status == 0xf0:
            if byte != 0xf7:
                continue
            message = b"\xf0" + vlq(len(payload)) + payload
        else:
            if len(payload) < (1 if status & 0xf0 in (0xc0, 0xd0) else 2):
                continue
            message = bytes((status,)) + payload
        moment = tick * 1000 * TICK // (5 * PIT)
        track.extend(vlq(moment - cursor) + message)
        cursor = moment
        payload.clear()
        if status == 0xf0:
            status = 0
    if payload:
        raise ValueError("Incomplete MPU message")
    track.extend(vlq(end * 1000 * TICK // (5 * PIT) - cursor) + b"\xff\x2f\0")
    return b"MThd" + struct.pack(">IHHH", 6, 0, 1, 500) + b"MTrk" + struct.pack(">I", len(track)) + track


def store_recording(rendered, destination, root, chunk_bytes=8 * 1024 * 1024):
    if rendered.stat().st_size <= chunk_bytes:
        rendered.replace(destination)
        return {"file": destination.relative_to(root).as_posix()}
    parts = []
    with wave.open(str(rendered), "rb") as source:
        params = source.getparams()
        frames = max(1, chunk_bytes // (params.sampwidth * params.nchannels))
        while audio := source.readframes(frames):
            part = destination.with_name(f"{destination.stem}-part{len(parts):03}.wav")
            with wave.open(str(part), "wb") as target:
                target.setparams(params)
                target.writeframes(audio)
            parts.append(part.relative_to(root).as_posix())
    return {"parts": parts}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--resources", type=Path, required=True)
    parser.add_argument("--device", choices=DRIVERS, required=True)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--renderer", help="vgm2wav for AdLib/Tandy, mt32emu-smf2wav for Roland")
    parser.add_argument("--rom-dir", type=Path, help="Directory containing the owner's MT-32 control and PCM ROMs")
    args = parser.parse_args()
    if args.out.resolve().is_relative_to(args.resources.resolve()):
        parser.error("Select an output directory outside the original installation")
    name = DRIVERS[args.device]
    source = (args.resources / name).read_bytes()
    known = json.loads((Path(__file__).resolve().parents[1] / "tests/fixtures/dos_reference.json").read_text())
    if hashlib.sha256(source).hexdigest() != known["companion_sha256"][name]:
        parser.error(f"Unsupported {name} revision")
    if args.renderer and args.device == "roland" and not args.rom_dir:
        parser.error("Roland rendering needs --rom-dir")
    bank = args.out / "audio" / args.device
    bank.mkdir(parents=True, exist_ok=True)
    cues = {}
    for command in range(3, 45):
        for variant in range(VARIANTS.get(command, 1)):
            events, end, loop = Driver(args.device, source).sequence(command, variant)
            stem = f"{command:02}-{variant}"
            is_midi = args.device == "roland"
            data = midi(events, end) if is_midi else vgm(args.device, events, end, loop)
            path = bank / (stem + (".mid" if is_midi else ".vgm"))
            path.write_bytes(data)
            if args.renderer:
                wav = bank / (stem + ".wav")
                with TemporaryDirectory(dir=bank) as temp:
                    target = Path(temp) / "output.wav"
                    if is_midi:
                        invocation = [args.renderer, "--rom-dir", str(args.rom_dir), "--sample-rate", "22050",
                                      "--output", str(target), str(path)]
                    else:
                        invocation = [args.renderer, "--loops", "1", "--fade", "0", "--samplerate", "22050", str(path), str(target)]
                    subprocess.run(invocation, check=True)
                    recording = store_recording(target, wav, args.out)
                cues[stem] = {**recording,
                              "end": end * 22050 * TICK // (5 * PIT),
                              "loop": -1 if loop is None else loop * 22050 * TICK // (5 * PIT)}
    if cues:
        config = args.out / "data" / "dos-audio-bank.json"
        config.parent.mkdir(parents=True, exist_ok=True)
        temporary = config.with_suffix(".tmp")
        temporary.write_text(json.dumps({"device": args.device, "variants": VARIANTS, "cues": cues}, indent=2), encoding="utf-8")
        temporary.replace(config)
    print(f"{args.device}: wrote {sum(VARIANTS.get(i, 1) for i in range(3, 45))} sequences to {bank}")


if __name__ == "__main__":
    main()
