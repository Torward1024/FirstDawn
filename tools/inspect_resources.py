"""Local fingerprints and PIC block metadata. Original files are read-only."""
import argparse
from collections import Counter
import hashlib
import json
from pathlib import Path
import struct

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--resources", type=Path, default=root / "Source_Resources")
parser.add_argument("--output", type=Path, default=root / "local" / "resources.json")
args = parser.parse_args()
if not args.resources.is_dir():
    parser.error("resource directory does not exist")
entries = []
for path in sorted(args.resources.iterdir()):
    if not path.is_file():
        continue
    data = path.read_bytes()
    entry = {"name": path.name, "size": len(data), "sha256": hashlib.sha256(data).hexdigest()}
    if path.suffix.upper() in {".PIC", ".MAP", ".PAL"}:
        blocks, offset = [], 0
        while offset < len(data):
            if len(data) - offset < 4:
                entry["error"] = f"truncated header at {offset}"
                break
            tag = data[offset:offset+2].decode("ascii", errors="replace")
            length = struct.unpack_from("<H", data, offset+2)[0]
            if length > len(data) - offset - 4:
                entry["error"] = f"truncated block at {offset}"
                break
            block = {"tag": tag, "offset": offset, "length": length}
            if tag in {"X0", "X1"} and length >= 5:
                w, h, bits = struct.unpack_from("<HHB", data, offset+4)
                block.update(width=w, height=h, max_bits=bits)
            blocks.append(block)
            offset += 4 + length
        entry["blocks"] = blocks
    entries.append(entry)
args.output.parent.mkdir(parents=True, exist_ok=True)
args.output.write_text(json.dumps({"schema_version": 1, "files": entries}, indent=2), encoding="utf-8")
print(f"Inspected {len(entries)} files; output: {args.output}")
print(dict(sorted(Counter(Path(e["name"]).suffix.upper() for e in entries).items())))
