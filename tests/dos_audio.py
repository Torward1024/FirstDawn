"""Check port timing and MIDI framing without any installed DOS assets."""
import hashlib
import json
from pathlib import Path
import struct
import sys
import wave

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
from import_dos_audio import Driver, TICK, PIT, midi, store_recording, vgm


def check(condition, name):
    if not condition:
        raise ValueError(name)


def check_vgm(data):
    end = 4 + struct.unpack_from("<I", data, 4)[0]
    check(data[:4] == b"Vgm " and end == len(data), "VGM header")
    offset = 0x34 + struct.unpack_from("<I", data, 0x34)[0]
    samples = 0
    events = []
    while offset < end:
        byte = data[offset]
        offset += 1
        if byte == 0x66:
            break
        if byte == 0x61:
            samples += struct.unpack_from("<H", data, offset)[0]
            offset += 2
        else:
            count = {0x50: 1, 0x5a: 2}[byte]
            events.append((samples, data[offset-1:offset+count]))
            offset += count
    check(offset == end and samples == struct.unpack_from("<I", data, 0x18)[0], "VGM elapsed samples")
    return events


def check_midi(data):
    check(data[:14] == bytes.fromhex("4d546864000000060000000101f4"), "MIDI timebase")
    check(data[14:18] == b"MTrk" and struct.unpack_from(">I", data, 18)[0] == len(data)-22, "MIDI track size")
    offset = 22
    clock = 0
    events = []

    def number():
        nonlocal offset
        value = 0
        while True:
            byte = data[offset]
            offset += 1
            value = (value << 7) | (byte & 127)
            if byte < 128:
                return value

    while offset < len(data):
        clock += number()
        status = data[offset]
        offset += 1
        if status == 0xff:
            kind = data[offset]
            offset += 1
            size = number()
            if kind == 0x2f:
                check(size == 0 and offset == len(data), "MIDI ending")
            elif kind == 0x51:
                check(data[offset:offset+size] == b"\x07\xa1\x20", "MIDI tempo")
        elif status == 0xf0:
            size = number()
            check(data[offset+size-1] == 0xf7, "Unterminated Roland timbre")
            events.append((clock, bytes([status]) + data[offset:offset+size]))
        else:
            check(0x80 <= status < 0xf0, "Unexpected MIDI command")
            size = 1 if status >> 4 in (12, 13) else 2
            check(all(x < 128 for x in data[offset:offset+size]), "Invalid MIDI data")
            events.append((clock, bytes([status]) + data[offset:offset+size]))
        offset += size
    return events


def mixer(executable):
    from array import array
    import subprocess
    from tempfile import TemporaryDirectory
    with TemporaryDirectory() as directory:
        root = Path(directory)
        (root / "data").mkdir()
        def tone(name, amplitude, frames):
            with wave.open(str(root / name), "wb") as sound:
                sound.setnchannels(2)
                sound.setsampwidth(2)
                sound.setframerate(22050)
                sound.writeframes(struct.pack("<hh", amplitude, amplitude) * frames)
            return {"file": name, "end": frames, "loop": -1}
        title = tone("title.wav", 8000, 2205)
        title.pop("file")
        title.update(store_recording(root/"title.wav", root/"title.wav", root, chunk_bytes=2048))
        check(len(title["parts"]) == 5, "Expected five PCM pieces")
        with wave.open(str(root/"title.wav")) as original:
            for part in title["parts"]:
                with wave.open(str(root/part)) as piece:
                    check(piece.readframes(piece.getnframes()) == original.readframes(piece.getnframes()), "PCM chunk boundary")
            check(not original.readframes(1), "Unconsumed PCM")
        title["loop"] = 0
        cues = {"03-0": title, "33-0": tone("phrase.wav", -6000, 2205)}
        (root/"data"/"dos-audio-bank.json").write_text(json.dumps({"variants":{"33":1}, "cues":cues}))
        recording = root / "output.raw"
        subprocess.run([Path(executable).resolve(), "--mixer", ".", recording.name], check=True, cwd=root)
        pcm = array("h")
        pcm.frombytes(recording.read_bytes())
        levels = []
        for value in pcm:
            if not levels or levels[-1] != value:
                levels.append(value)
        if levels and levels[0] == 0:
            levels.pop(0)
        check(levels == [8000, 4000, -3000, 4000, 0], "Title loop, half volume, interlude, resume and mute: "+str(levels))


def main():
    fixture = [(0, b"\x50\x80"), (910, b"\x50\x12")]
    data = vgm("tandy", fixture, 1000, 910)
    check(check_vgm(data) == [(t*44100*TICK//(5*PIT), v) for t,v in fixture], "PSG waits, including long waits")
    offset = 0x1c + struct.unpack_from("<I", data, 0x1c)[0]
    check(data[offset:offset+2] == b"\x50\x12", "VGM loop address")
    data = midi([(0,bytes([b])) for b in [0xf0,0x41,0x10,0xf7,0x91,60,64]] +
                [(720,bytes([b])) for b in [61,65,0xc1,7]], 721)
    notes = check_midi(data)
    check([n for t,n in notes] == [b"\xf0\x41\x10\xf7",b"\x91\x3c\x40",b"\x91\x3d\x41",b"\xc1\x07"],
          "SysEx, running status and program length")
    check(notes[-1][0] == 720*1000*TICK//(5*PIT), "MPU timing")

    if len(sys.argv) == 3 and sys.argv[1] == "--mixer":
        mixer(sys.argv[2])
    elif len(sys.argv) > 1:
        install = Path(sys.argv[1])
        facts = json.loads((ROOT / "tests/fixtures/presentation.json").read_text())["drivers"]
        quiet = Driver("silent", (install/"NSOUND.CVL").read_bytes())
        for cue in range(45):
            quiet.call(1,cue,3)
            quiet.call(3)
            quiet.call(4)
        check(not quiet.events, "No Sound driver emitted music")
        for mod in map(Path,sys.argv[2:]):
            manifest = mod/"data"/"dos-audio-bank.json"
            recordings = json.loads(manifest.read_text())["cues"] if manifest.exists() else {}
            for bank in (mod/"audio").iterdir():
                is_midi = bank.name == "roland"
                files = sorted(bank.glob("*.mid" if is_midi else "*.vgm"))
                check(len(files)==49, "Incomplete "+bank.name+" bank")
                file_hash = lambda path: hashlib.sha256(path.read_bytes()).digest()
                voices = {file_hash(p) for p in files if p.stem.startswith("33-")}
                check(len(voices)==(6 if is_midi else 7), "Native audience phrase cycle for "+bank.name)
                check(len({file_hash(p) for p in files if p.stem.startswith("35-")})==2, "Alternating celebration endings")
                digest = hashlib.sha256()
                for path in files:
                    data = path.read_bytes()
                    digest.update(path.name.encode()+b"\0"+hashlib.sha256(data).digest())
                    (check_midi if is_midi else check_vgm)(data)
                    if recordings:
                        cue = recordings[path.stem]
                        parts = cue.get("parts") or [cue["file"]]
                        frames = 0
                        for part in parts:
                            with wave.open(str(mod/part)) as audio:
                                check(audio.getnchannels() in (1, 2) and audio.getframerate()==22050, part)
                                frames += audio.getnframes()
                        check(frames + 1 >= cue["end"], "Short recording "+path.stem)
                check(digest.hexdigest()==facts[bank.name], "Native event comparison for "+bank.name)
    print("DOS audio comparisons passed")


if __name__=="__main__":
    main()
