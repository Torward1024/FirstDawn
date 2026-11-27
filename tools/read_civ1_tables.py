"""Read catalog facts from the supported DOS executable, without exporting code/assets."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import struct
import sys

SUPPORTED_SHA256 = "68c4ef132963b066fbeb42314047856ff8f9792a5fde2bdbc05bb23a0ec54970"
OFFSETS = {"technologies": 0x2A68A, "buildings": 0x2AD4A,
           "wonder_expiry": 0x2B2AE, "units": 0x2B2DA,
           "city_names": 0x26180, "civilizations": 0x2B6CC}


def unpack_exepack(executable):
    """Decode the root load image. Appended overlay images are not exported."""
    if len(executable) < 28 or executable[:2] != b"MZ":
        raise ValueError("Invalid DOS MZ header")
    header = struct.unpack_from("<14H", executable)
    start = header[4] * 16
    stub = start + header[11] * 16
    if start < 28 or stub + 16 > len(executable):
        raise ValueError("Invalid EXEPACK header location")
    packed_header = struct.unpack_from("<8H", executable, stub)
    size = packed_header[6] * 16
    if packed_header[7] != 0x4252 or not size or size > 16 * 1024 * 1024:
        raise ValueError("Unsupported EXEPACK header")
    packed = executable[start:stub]
    source, destination = len(packed), size
    image = bytearray(size)
    while source and packed[source - 1] == 0xFF:
        source -= 1
    while True:
        if source < 3:
            raise ValueError("Truncated EXEPACK command")
        command = packed[source - 1]
        count = struct.unpack_from("<H", packed, source - 3)[0]
        source -= 3
        if not count or count > destination:
            raise ValueError("Invalid EXEPACK output length")
        destination -= count
        if command & 0xFE == 0xB0:
            if not source:
                raise ValueError("Truncated EXEPACK fill")
            source -= 1
            image[destination:destination + count] = bytes([packed[source]]) * count
        elif command & 0xFE == 0xB2:
            if count > source:
                raise ValueError("Truncated EXEPACK literal")
            source -= count
            image[destination:destination + count] = packed[source:source + count]
        else:
            raise ValueError("Invalid EXEPACK command")
        if command & 1:
            break
    if source != destination:
        raise ValueError("Inconsistent EXEPACK prefix")
    image[:source] = packed[:source]
    return bytes(image)


def read_rows(image, offset, count, width, name_width, fields):
    if offset < 0 or offset + count * width > len(image):
        raise ValueError("Truncated catalog table")
    rows = []
    for index in range(count):
        row = image[offset + index * width:offset + (index + 1) * width]
        raw_name = row[:name_width].split(b"\0", 1)[0]
        if not raw_name or any(byte < 32 or byte >= 127 for byte in raw_name):
            raise ValueError("Invalid catalog name")
        values = struct.unpack_from(fields, row, name_width)
        rows.append({"index": index, "name": raw_name.decode("ascii"), "values": list(values)})
    return rows


def catalog(executable):
    digest = hashlib.sha256(executable).hexdigest()
    if digest != SUPPORTED_SHA256:
        raise ValueError("Unrecognized CIV.EXE revision; table offsets require verification")
    image = unpack_exepack(executable)
    technologies = read_rows(image, OFFSETS["technologies"], 72, 22, 20, "<bb")
    buildings = read_rows(image, OFFSETS["buildings"], 46, 30, 24, "<3h")
    units = read_rows(image, OFFSETS["units"], 28, 34, 12, "<11h")
    expiry = list(struct.unpack_from("<22h", image, OFFSETS["wonder_expiry"]))
    cities = []
    leaders = []
    personalities = []
    for nation in range(14):
        cities.append([image[OFFSETS["city_names"] + (nation * 16 + city) * 13:
                             OFFSETS["city_names"] + (nation * 16 + city + 1) * 13]
                       .split(b"\0", 1)[0].decode("ascii").strip() for city in range(16)])
        record = nation if nation < 7 else nation + 1
        start = OFFSETS["civilizations"] + record * 58
        leaders.append(image[start:start + 16].split(b"\0", 1)[0].decode("ascii"))
        personalities.append(dict(zip(("aggression","expansion","civilization"),struct.unpack_from("<3h",image,start+48))))
    return {"sha256": digest, "root_image_size": len(image), "offsets": OFFSETS,
            "technologies": technologies, "units": units, "buildings": buildings,
            "wonder_expiry": expiry, "city_names": cities, "leaders": leaders, "personalities": personalities}


def check_rules(data, rules):
    normalize = lambda name: re.sub("[^a-z0-9]", "", name.lower())
    tech_by_name = {normalize(t["name"]): t for t in rules["technologies"]}
    tech_ids = {}
    differences = []
    ordinary = data["technologies"][:67]
    for row in ordinary + [data["technologies"][71]]:
        candidate = tech_by_name.get(normalize(row["name"]))
        if candidate is None:
            differences.append("Missing technology: " + row["name"])
        else:
            tech_ids[row["index"]] = candidate["id"]
    if differences:
        return differences
    expected_order = [tech_ids.get(index) for index in range(72)]
    if rules["research"]["offer_selection"]["order"] != expected_order:
        differences.append("Native research offer slot order")
    for row in ordinary:
        expected = [tech_ids[index] for index in row["values"] if index >= 0]
        candidate = tech_by_name[normalize(row["name"])]
        if candidate["requires"] != expected:
            differences.append("Technology prerequisites: " + row["name"])
    future = tech_by_name[normalize(data["technologies"][71]["name"])]
    if not future.get("repeatable") or set(future["requires"]) != set(tech_ids[i] for i in range(67)):
        differences.append("Future Tech fallback/repetition")
    for kind in ("units", "buildings"):
        rows = data[kind] if kind == "units" else data[kind][1:]
        candidates = {normalize(item["name"]): item for item in rules[kind]}
        if len(candidates) != len(rows):
            differences.append("Catalog count: " + kind)
        for row in rows:
            item = candidates.get(normalize(row["name"]))
            if item is None:
                differences.append("Missing " + kind + ": " + row["name"])
                continue
            values = row["values"]
            if kind == "units":
                obsolete, domain, moves, fuel, attack, defense, cost, sight, cargo, _, required = values
                expected = {"domain": ["land", "air", "sea"][domain], "movement_thirds": moves * 3,
                            "fuel_turns": fuel, "attack": attack, "defense": defense,
                            "shield_cost": cost * 10, "sight": max(1, sight), "transport_capacity": cargo,
                            "obsolete_by": tech_ids.get(obsolete)}
            else:
                cost, upkeep, required = values
                obsolete = data["wonder_expiry"][row["index"] - 24] if row["index"] >= 25 else 127
                expected = {"shield_cost": cost * 10, "maintenance": upkeep,
                            "obsolete_by": tech_ids.get(obsolete)}
            expected["requires"] = [] if required < 0 else [tech_ids[required]]
            for key, value in expected.items():
                if item.get(key) != value:
                    differences.append(f"{row['name']}: {key}")
    order = ["romans", "babylonians", "germans", "egyptians", "americans", "greeks", "indians",
             "russians", "zulus", "french", "aztecs", "chinese", "english", "mongols"]
    nations = {item["id"]: item for item in rules["civilizations"]}
    for i, name in enumerate(order):
        if name not in nations or nations[name]["city_names"] != data["city_names"][i] or nations[name]["leader"] != data["leaders"][i]:
            differences.append("Civilization names/leader: " + name)
        if name not in nations or nations[name].get("personality") != data["personalities"][i]:
            differences.append("Civilization personality: " + name)
    return differences


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("executable", type=Path)
    parser.add_argument("--check-rules", type=Path)
    args = parser.parse_args()
    try:
        data = catalog(args.executable.read_bytes())
        if args.check_rules:
            differences = check_rules(data, json.loads(args.check_rules.read_text(encoding="utf-8")))
            if differences:
                raise ValueError("Catalog mismatch:\n" + "\n".join(differences))
            print("CIV.EXE catalog matches: 68 technologies, 28 units, 45 products, 14 civilizations")
        else:
            print(json.dumps(data, indent=2))
    except (OSError, ValueError, KeyError, struct.error) as error:
        print(str(error), file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
