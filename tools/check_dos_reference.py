"""Identify the licensed DOS reference and optionally replay a saved screen comparison."""
import argparse
import hashlib
import json
from pathlib import Path
import struct

from read_civ1_tables import SUPPORTED_SHA256


def digest(data):
    return hashlib.sha256(data).hexdigest()


def report_frame_digest(capture):
    from PIL import Image
    with Image.open(capture) as source:
        width, height = source.size
        fitted_width = min(width, height * 320 // 200)
        fitted_height = fitted_width * 200 // 320
        if fitted_width < 320:
            raise ValueError("Report capture is smaller than the DOS canvas")
        x, y = (width - fitted_width) // 2, (height - fitted_height) // 2
        frame = source.crop((x, y, x + fitted_width, y + fitted_height)).convert("RGB")
        return digest(frame.resize((320, 200), Image.Resampling.NEAREST).tobytes())


def saved_city(data, slot):
    if len(data) != 37856 or not 0 <= slot < 128:
        raise ValueError("Expected the supported 37,856-byte SVE and a valid city slot")
    position = 0x1508 + 28 * slot
    x, y, status, size = struct.unpack_from("<BBbB", data, position + 4)
    if status == -1 or x >= 80 or y >= 50 or not size:
        raise ValueError("Selected city slot is empty or invalid")
    name_at = 0x6970 + 13 * data[position + 22]
    name = data[name_at:name_at + 13].split(b"\0", 1)[0].decode("cp437").rstrip()
    turn, owner, _, _, year, difficulty = struct.unpack_from("<6h", data)
    return dict(turn=turn, player=owner, year=year, difficulty=difficulty,
                city=name, x=x, y=y, population=size, city_owner=data[position + 11])


def driver_header(data):
    if len(data) < 28 or data[:2] != b"MZ":
        raise ValueError("Expected a DOS sound driver")
    image = 16 * struct.unpack_from("<H", data, 8)[0]
    if image < 28 or len(data) < image + 50:
        raise ValueError("Truncated driver header")
    code, variables, resident, first, count = struct.unpack_from("<5H", data, image + 40)
    if not count or image + 50 + 2 * count > len(data) or variables * 16 + image > len(data):
        raise ValueError("Invalid driver export table")
    entries = struct.unpack_from(f"<{count}H", data, image + 50)
    if any(image + 16 * code + offset >= len(data) for offset in entries):
        raise ValueError("Driver export lies outside the image")
    return dict(label=data[image+16:image+36].decode("ascii"), data_segment=variables,
                data_bytes=resident, first_export=first, exports=list(entries))


def check_city_frames(folder):
    from PIL import Image
    cases = json.loads((Path(__file__).resolve().parents[1] / "tests/fixtures/city_frames.json").read_text())
    compared = {}
    for name, case in cases.items():
        with Image.open(folder / (name + ".bmp")) as source:
            if source.width % 320 or source.height % 200 or source.width // 320 != source.height // 200:
                raise ValueError(f"{name} is not an integer-scaled DOS city frame")
            image = source.convert("RGB").resize((320, 200), Image.Resampling.NEAREST).crop(case["rectangle"])
        if digest(image.tobytes()) != case["rgb_sha256"]:
            raise ValueError(f"Original city frame mismatch in {name}")
        compared[name] = image.width * image.height
    return compared


def check(folder, capture=None, slot_files=None, science_report=None, map_frame=None, map_scale=1, city_frames=None):
    reference = json.loads((Path(__file__).resolve().parents[1] / "tests/fixtures/dos_reference.json").read_text())
    checksums = {**reference["companion_sha256"], "CIV.EXE": SUPPORTED_SHA256}
    for name, expected in checksums.items():
        if digest((folder / name).read_bytes()) != expected:
            raise ValueError(f"Reference fingerprint mismatch for {name}")
    drivers = {name: driver_header((folder / name).read_bytes()) for name in reference["drivers"]}
    for name, values in reference["drivers"].items():
        actual = drivers[name]
        if [actual["data_segment"], actual["data_bytes"], actual["first_export"], len(actual["exports"])] != values:
            raise ValueError(f"Driver layout mismatch for {name}")
    result = {"edition": reference["edition"], "drivers": drivers}
    if slot_files or capture:
        save_folder = slot_files or folder
        for name, expected in reference["slot_sha256"].items():
            if digest((save_folder / name).read_bytes()) != expected:
                raise ValueError(f"Reference slot mismatch for {name}")
        result["slot"] = saved_city((save_folder / "CIVIL1.SVE").read_bytes(), reference["city_slot"])
        if result["slot"] != reference["slot"]:
            raise ValueError("Reference city disagrees with the DOS save")
    if capture:
        from PIL import Image
        with Image.open(capture) as source:
            image = source.convert("RGB")
        if image.size != (320, 200):
            raise ValueError("Expected an unscaled DOSBox capture")
        for crop, expected in reference["happy_pixels"]:
            if digest(image.crop(tuple(crop)).tobytes()) != expected:
                raise ValueError(f"Reference pixel mismatch in {crop}")
        result["screen"] = "Tenochtitlan HAPPY"
    if science_report:
        if report_frame_digest(science_report) != reference["science_report_rgb_sha256"]:
            raise ValueError("Science Report differs from the DOS RGB frame")
        result["science_report"] = "Rome, 3940 BC, Alphabet, 64000 matching RGB pixels"
    if map_frame:
        from PIL import Image
        with Image.open(map_frame) as picture:
            if map_scale<1 or picture.width<320*map_scale or picture.height<200*map_scale:
                raise ValueError("Map capture is smaller than the specified DOS scale")
            frame=picture.convert("RGB").crop((0,0,320*map_scale,200*map_scale)).resize((320,200), Image.Resampling.NEAREST)
        for box, expected in reference["map_frame_pixels"]:
            if digest(frame.crop(box).tobytes()) != expected:
                raise ValueError(f"World map differs from DOS at {box}")
        result["map_frame"]="Menu and minimap border match the DOS RGB samples"
    if city_frames:
        result["city_pixels"] = check_city_frames(city_frames)
    return result


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("--slot-files", type=Path, help="Directory containing the private reference SVE/MAP pair")
    parser.add_argument("--capture", type=Path, help="Unscaled reference HAPPY capture (requires Pillow)")
    parser.add_argument("--science-report", type=Path, help="DOS or FirstDawn capture of the opening_science_report scenario (requires Pillow)")
    parser.add_argument("--map-frame", type=Path, help="DOS or FirstDawn world map capture (requires Pillow)")
    parser.add_argument("--city-frames", type=Path, help="Directory of Moscow and Tenochtitlan city BMP captures (requires Pillow)")
    parser.add_argument("--map-scale", type=int, default=1, help="Integer display scale of the map capture")
    args = parser.parse_args()
    try:
        print(json.dumps(check(args.folder, args.capture, args.slot_files, args.science_report, args.map_frame, args.map_scale, args.city_frames), indent=2))
    except (OSError, ValueError, ImportError) as exc:
        parser.exit(1, f"{exc}\n")
