"""Validate the parity backlog and generate reports without reading original assets."""
import argparse
from collections import Counter
import hashlib
import json
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[1]
STATUSES = {"verified", "partial", "missing", "unresearched"}
CATALOGS = ("technologies", "units", "buildings", "civilizations", "terrains", "governments")


def unique(rows, label):
    result = {row["id"]: row for row in rows}
    if len(result) != len(rows):
        raise ValueError("Duplicate " + label)
    return result


def validate(registry, rules, header, root=ROOT):
    if registry["schema_version"] != 1:
        raise ValueError("Unsupported parity registry version")
    packages = unique(registry["packages"], "package")
    requirements = unique(registry["requirements"], "requirement")
    evidence = unique(registry["evidence"], "evidence")
    ranks = [p["rank"] for p in packages.values()]
    if sorted(ranks) != list(range(1, len(ranks) + 1)):
        raise ValueError("Package ranks must be consecutive and unique")
    for package in packages.values():
        for dependency in package["depends_on"]:
            if dependency not in packages or packages[dependency]["rank"] >= package["rank"]:
                raise ValueError("Package dependency must precede its consumer")
    for row in requirements.values():
        if row["status"] not in STATUSES or row["package"] not in packages:
            raise ValueError("Invalid status/package: " + row["id"])
        if row["kind"] not in {"rule", "screen", "asset", "compatibility"}:
            raise ValueError("Invalid requirement kind: " + row["id"])
        if not row["acceptance"].strip():
            raise ValueError("Missing acceptance: " + row["id"])
        for ref in row.get("evidence", []):
            if ref not in evidence:
                raise ValueError("Unknown evidence: " + ref)
        for ref in row.get("screens", []):
            if ref not in requirements or requirements[ref]["kind"] != "screen":
                raise ValueError("Unknown screen: " + ref)
        for path in row.get("code", []) + row.get("tests", []):
            target = (root / path).resolve()
            if not target.is_relative_to(root.resolve()) or not target.is_file():
                raise ValueError("Invalid implementation/test path: " + path)
        if row["status"] == "verified" and (
            not row.get("evidence") or not row.get("tests") or not row.get("comparison")
        ):
            raise ValueError("Verified requirement needs evidence, tests and comparison: " + row["id"])
    # Every command is accounted for, including declared but unsupported commands.
    match = re.search(r"enum class Order\s*\{([^}]+)\}", header)
    if not match:
        raise ValueError("Cannot locate Order enum")
    commands = {name.strip() for name in match[1].split(",") if name.strip()}
    if commands != set(registry["commands"]):
        raise ValueError("Order coverage differs: " + ", ".join(sorted(commands ^ set(registry["commands"]))))
    for name, entry in registry["commands"].items():
        if entry["status"] not in STATUSES or entry["requirement"] not in requirements:
            raise ValueError("Invalid command coverage: " + name)
        if entry["status"] == "verified" and not entry.get("comparison"):
            raise ValueError("Command verification needs comparison: " + name)
    if set(registry["catalogs"]) != set(CATALOGS):
        raise ValueError("Catalog groups differ")
    for name in CATALOGS:
        group = registry["catalogs"][name]
        entries = unique(group["entries"], name)
        if set(entries) != {row["id"] for row in rules[name]}:
            raise ValueError("Catalog coverage differs: " + name)
        if group["requirement"] not in requirements:
            raise ValueError("Unknown catalog requirement: " + name)
        for entry in entries.values():
            if entry["status"] not in STATUSES:
                raise ValueError("Invalid catalog status: " + name)
            if entry.get("requirement", group["requirement"]) not in requirements:
                raise ValueError("Unknown catalog entry requirement: " + entry["id"])
            if entry["status"] == "verified" and not entry.get("comparison"):
                raise ValueError("Catalog presence is not behavior verification: " + entry["id"])
    expected_effects = {
        name + "." + key
        for name in CATALOGS for row in rules[name] for key in row.get("effects", {})
    }
    effects = unique(registry["effects"], "effect")
    if set(effects) != expected_effects:
        raise ValueError("Effect coverage differs")
    for effect in effects.values():
        if effect["status"] not in STATUSES or effect["requirement"] not in requirements:
            raise ValueError("Invalid effect coverage: " + effect["id"])
        if effect["status"] == "verified" and not effect.get("comparison"):
            raise ValueError("Effect verification needs comparison: " + effect["id"])
    expected_modules = {"root"} | {f"overlay-{i:02}" for i in range(1, 24)}
    modules = unique(registry["native_modules"], "native module")
    if set(modules) != expected_modules:
        raise ValueError("Native module coverage differs")
    catalog = json.loads((root/"docs/native_map.json").read_text(encoding="utf8"))
    overlays = unique(catalog["overlays"], "overlay map")
    if set(overlays) != expected_modules - {"root"}:
        raise ValueError("Missing native overlay map")
    resident = catalog["root"]
    cursor = int(resident["game_start"], 16)
    for part in resident["modules"]:
        base = int(part["segment"], 16) * 16
        for start, stop, owner, purpose in part["functions"]:
            if int(start, 16) != cursor or not base <= cursor < int(stop, 16) <= base + 65536 or owner not in requirements or not purpose:
                raise ValueError("Incomplete resident routine map: " + part["name"])
            cursor = int(stop, 16)
    if cursor != int(resident["game_end"], 16):
        raise ValueError("Invalid native resident extent")
    cursor = 0
    for start,stop,owner,purpose in catalog["services"]["image_regions"]:
        if int(start,16) != cursor or int(stop,16) <= cursor or not purpose or owner not in set(requirements) | {"runtime","data","overlay-window"}:
            raise ValueError("Incomplete resident image classification")
        cursor = int(stop,16)
    if cursor != 0x30c60:
        raise ValueError("Unclassified resident image tail")
    for module in modules.values():
        if module["status"] not in {"partial", "unresearched", "verified"}:
            raise ValueError("Invalid native module status")
        if module["status"] == "verified" and module.get("semantic_map") != "docs/native_map.json#"+module["id"]:
            raise ValueError("Native module needs a complete semantic map")
        if module["id"] in overlays:
            mapped = overlays[module["id"]]
            end = 0
            for start, stop, owner, purpose in mapped["functions"]:
                if int(start,16)!=end or int(stop,16)<=end or owner not in requirements or not purpose:
                    raise ValueError("Incomplete native routine map: "+module["id"])
                end = int(stop,16)
            if end != mapped["code_end"] or not end <= mapped["bytes"] <= end+1:
                raise ValueError("Invalid native overlay extent: "+module["id"])
        for span in module["inspected_spans"]:
            if int(span["start"], 16) >= int(span["end_exclusive"], 16):
                raise ValueError("Invalid native span")
            if span["requirement"] not in requirements:
                raise ValueError("Unknown native span requirement")
    if registry["semantic_extraction_complete"] != all(m["status"] == "verified" for m in modules.values()):
        raise ValueError("Native completion differs from the module census")


def render(registry):
    counts = Counter(r["status"] for r in registry["requirements"])
    lines = [
        "# Original parity backlog", "",
        "Generated from [parity.json](parity.json) by `python tools/check_parity.py --write-report`.",
        "Package ranks describe dependencies; [ROADMAP.md](ROADMAP.md) defines the active delivery order.",
        "All entries count toward complete DOS parity. See [the implementation audit](IMPLEMENTATION_STATUS.md) for release coverage.",
        "Statuses describe complete behavior/presentation, not catalog presence. Broad partial",
        "items can contain tested subrules. No completion percentage is inferred from this inventory.", "",
        "Requirements: " + ", ".join(f"{s}: {counts[s]}" for s in sorted(STATUSES)) + ".",
        "See [the extraction strategy](PARITY.md) for evidence and release gates.", "",
    ]
    for package in sorted(registry["packages"], key=lambda p: p["rank"]):
        lines += [f"## {package['rank']}. {package['title']}", "",
                  package["outcome"], "",
                  "Dependencies: " + (", ".join(package["depends_on"]) or "none") + ".", "",
                  "| ID | Kind | Status | Acceptance / remaining comparison |",
                  "| --- | --- | --- | --- |"]
        for row in registry["requirements"]:
            if row["package"] == package["id"]:
                lines.append(f"| `{row['id']}` | {row['kind']} | {row['status']} | {row['acceptance']} |")
        lines.append("")
    open_comparisons = [row for row in registry["requirements"] if row["status"] == "partial" and row.get("comparison")]
    if open_comparisons:
        lines += ["## Open comparisons", ""]
        for row in open_comparisons:
            lines += [f"**{row['id']}**. {row['comparison']}", ""]
    lines += ["## Declared commands", "",
              "| Command | Status | Requirement |", "| --- | --- | --- |"]
    for name, entry in registry["commands"].items():
        lines.append(f"| {name} | {entry['status']} | `{entry['requirement']}` |")
    lines += ["", "## Catalog coverage", "",
              "Every current ID is listed in parity.json. These statuses concern behavior;",
              "the native table reader separately checks the documented data fields.", "",
              "| Catalog | Entries | Behavior status |", "| --- | --- | --- |"]
    for name, group in registry["catalogs"].items():
        summary = Counter(e["status"] for e in group["entries"])
        lines.append(f"| {name} | {len(group['entries'])} | " +
                     ", ".join(f"{k}: {v}" for k, v in sorted(summary.items())) + " |")
    lines += ["", f"All {len(registry['effects'])} distinct catalog effect keys are also inventoried.",
              "An effect key is not proof that a handler consumes it.", "",
              "| Effect with a confirmed missing consumer | Requirement |", "| --- | --- |"]
    for entry in registry["effects"]:
        if entry["status"] == "missing":
            lines.append(f"| `{entry['id']}` | `{entry['requirement']}` |")
    lines += ["",
              "## Native coverage gaps", "",
              "| Module | Status | Inspected anchors |", "| --- | --- | --- |"]
    for module in registry["native_modules"]:
        spans = "; ".join(s["start"] + ".." + s["end_exclusive"] + " (exclusive)"
                          for s in module["inspected_spans"]) or "No reviewed spans indexed"
        lines.append(f"| {module['id']} | {module['status']} | {spans} |")
    lines += ["", "The [native map](native_map.json) assigns the resident game functions and every overlay routine to requirements.",
              "The licensed checker follows branches, validates switch tables and padding and resolves the unit visitor callbacks.", ""]
    return "\n".join(lines)


def leaves(value, path=""):
    """Export every configured value, retaining empty containers and JSON pointer escaping."""
    if isinstance(value, (dict, list)) and value:
        pairs = value.items() if isinstance(value, dict) else enumerate(value)
        for key, child in pairs:
            token = str(key).replace("~", "~0").replace("/", "~1")
            yield from leaves(child, path + "/" + token)
    else:
        yield {"pointer": path, "value": value}


def export_local(registry, rules, native_dir):
    report = {"scope": "Configured rules and open parity work; not all native semantics.",
              "requirements": registry["requirements"], "commands": registry["commands"],
              "catalogs": registry["catalogs"], "effects": registry["effects"],
              "configured_values": list(leaves(rules)), "native_modules": []}
    for module in registry["native_modules"]:
        entry = dict(module)
        if native_dir:
            name = "civ-unpacked-image.bin" if module["id"] == "root" else module["id"] + ".bin"
            path = native_dir / name
            if path.is_file():
                data = path.read_bytes()
                entry.update(size=len(data), sha256=hashlib.sha256(data).hexdigest(),
                             provenance="Local derivative; source identity must be verified separately")
            else:
                entry["file_status"] = "absent"
        report["native_modules"].append(entry)
    destination = ROOT / "local/parity/inventory.json"
    destination.parent.mkdir(parents=True, exist_ok=True)
    destination.write_text(json.dumps(report, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    return destination


def validate_status_documents(registry, root=ROOT):
    statuses = ("verified", "partial", "missing", "unresearched")
    rows = registry["requirements"]
    totals = Counter(row["status"] for row in rows)
    count = (f"{totals['verified']} verified, {totals['partial']} partial, "
             f"{totals['missing']} missing and {totals['unresearched']} unresearched")
    audit = (root / "docs/IMPLEMENTATION_STATUS.md").read_text(encoding="utf-8")
    roadmap = (root / "docs/ROADMAP.md").read_text(encoding="utf-8")
    for name, document in (("IMPLEMENTATION_STATUS.md", audit), ("ROADMAP.md", roadmap)):
        if re.findall(r"\d+ verified, \d+ partial, \d+ missing and \d+ unresearched", document) != [count]:
            raise ValueError(f"Update the current requirement counts in {name}")
    for package in registry["packages"]:
        counts = Counter(row["status"] for row in rows if row["package"] == package["id"])
        expected = "| " + package["title"] + " | " + " | ".join(str(counts[s]) for s in statuses) + " |"
        if expected not in audit.splitlines():
            raise ValueError("Update the implementation audit row for " + package["title"])
    version = re.search(r'FIRSTDAWN_VERSION "([0-9.]+)"', (root / "src/Version.h").read_text(encoding="utf-8"))[1]
    cmake = (root / "CMakeLists.txt").read_text(encoding="utf-8")
    log = (root / "CHANGELOG.md").read_text(encoding="utf-8")
    if f"VERSION {version} " not in cmake or f"## [{version}]" not in log or f"**{version}**" not in audit:
        raise ValueError("Align the executable, CMake, changelog and implementation audit versions")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--write-report", action="store_true")
    parser.add_argument("--export-local", action="store_true")
    parser.add_argument("--native-dir", type=Path, help="Optional directory of private unpacked images")
    args = parser.parse_args()
    try:
        registry = json.loads((ROOT / "docs/parity.json").read_text(encoding="utf-8"))
        rules = json.loads((ROOT / "assets/data/rules.json").read_text(encoding="utf-8"))
        validate(registry, rules, (ROOT / "src/game/Game.h").read_text(encoding="utf-8"))
        validate_status_documents(registry)
        text = render(registry)
        report_path = ROOT / "docs/PARITY_STATUS.md"
        if args.write_report:
            report_path.write_text(text, encoding="utf-8")
        elif not report_path.is_file() or report_path.read_text(encoding="utf-8") != text:
            raise ValueError("Parity report is stale; run with --write-report")
        if args.export_local:
            print(export_local(registry, rules, args.native_dir))
        elif args.native_dir:
            raise ValueError("--native-dir requires --export-local")
        print(f"Parity inventory passed: {len(registry['requirements'])} requirements, "
              f"{len(registry['commands'])} commands, "
              f"{sum(len(g['entries']) for g in registry['catalogs'].values())} catalog entries, "
              f"{len(registry['effects'])} effect keys, {len(registry['native_modules'])} native modules")
        return 0
    except (OSError, ValueError, KeyError, TypeError) as error:
        print(str(error), file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
