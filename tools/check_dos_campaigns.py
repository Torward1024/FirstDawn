"""Compare playable imports with the owned DOS save dispatcher, replay reader and calendar.

Run from the project root after building firstdawn_dos_save_tests. Requires Unicorn.
Only local temporary saves and numeric observations are produced.
"""
import argparse
import hashlib
import json
import os
import re
import struct
import subprocess
import tempfile
from pathlib import Path

from unicorn import Uc, UC_ARCH_X86, UC_MODE_16, UC_HOOK_CODE
from unicorn.x86_const import (UC_X86_REG_AX, UC_X86_REG_BP, UC_X86_REG_CS, UC_X86_REG_DS,
                               UC_X86_REG_ES, UC_X86_REG_IP, UC_X86_REG_SP, UC_X86_REG_SS)

from read_civ1_tables import SUPPORTED_SHA256, unpack_exepack
from check_dos_reference import report_frame_digest


DATA = 0x60000
CODE = 0x40000


def overlays(image):
    offset = 0
    modules = {}
    while offset < len(image):
        if image[offset:offset+2] != b"MZ":
            raise ValueError("Invalid overlay header")
        head = struct.unpack_from("<14H", image, offset)
        size = (head[2] - 1) * 512 + (head[1] or 512)
        if not 28 <= head[4]*16 <= size or offset + size > len(image):
            raise ValueError("Invalid overlay extent")
        modules[head[13]] = image[offset+head[4]*16:offset+size]
        offset += (size+511)//512*512
    return modules


def word(cpu, address):
    return int.from_bytes(cpu.mem_read(address, 2), "little")


def put(cpu, address, value):
    cpu.mem_write(address, struct.pack("<H", value & 0xffff))


def check_module_anchors(image, modules, entries):
    count = 0
    for module in entries:
        for span in module["inspected_spans"]:
            name = span.get("data_reference")
            if not name:
                continue
            address = int(span["start"],16)
            code = modules[int(module["id"].split("-")[1])]
            if code[address] != 0xb8 or code[address+3] != 0x50:
                raise ValueError(f"Unexpected reference instruction in {module['id']} at {address:#x}")
            offset = 0x2a1b0 + struct.unpack_from("<H",code,address+1)[0]
            literal = image[offset:offset+len(name)]
            if literal != name.encode("ascii"):
                raise ValueError(f"Unmatched reference to {name} in {module['id']}")
            count += 1
    return count


def slot_menu(image, overlay, saves, writing):
    """Run the DOS slot loop and header formatter with a read-only directory."""
    cpu = Uc(UC_ARCH_X86, UC_MODE_16)
    cpu.mem_map(0, 0x100000)
    cpu.mem_write(0, image[:0x2a1b0])
    cpu.mem_write(DATA, image[0x2a1b0:][:65536])
    cpu.mem_write(CODE, overlay)
    for reg in (UC_X86_REG_DS, UC_X86_REG_ES, UC_X86_REG_SS):
        cpu.reg_write(reg, DATA // 16)
    cpu.reg_write(UC_X86_REG_CS, CODE // 16)
    cpu.reg_write(UC_X86_REG_SP, 0xd000)
    cpu.mem_write(DATA+0xd000, struct.pack("<3H", 0, 0x9000, 0xffff))
    # The virtual installation is already mounted. Skip drive hardware and mouse services.
    cpu.mem_write(CODE+0x5f6, b"\xb8\x02\x00\xcb")
    current = b""
    cursor = 0
    rows = None

    def at_stack(n):
        return word(cpu, DATA+cpu.reg_read(UC_X86_REG_SP)+2*n)

    def cstring(address):
        return bytes(cpu.mem_read(DATA+address, 1024)).split(b"\0", 1)[0]

    def trace(c, address, size, unused):
        nonlocal current, cursor, rows
        if c.reg_read(UC_X86_REG_CS) != CODE // 16 or c.mem_read(address, 1)[0] != 0x9a:
            return
        offset, segment = struct.unpack("<HH", c.mem_read(address+1, 4))
        if (segment, offset) == (0x237, 0xa):
            if (at_stack(1), at_stack(2)) != (48, 33 if writing else 65):
                raise ValueError("Unexpected DOS file menu position")
            rows = cstring(at_stack(0)).decode("cp437").splitlines()
            c.emu_stop()
            return
        result = 0
        if segment == 0x2058:
            if offset == 0x17e6:  # open
                slot = int(chr(cstring(at_stack(0))[7]))
                current, cursor = saves.get(slot, b""), 0
                result = 3 if current else 0xffff
            elif offset == 0x176c:  # lseek
                cursor = at_stack(1) + (at_stack(2) << 16)
                result = cursor
            elif offset == 0x198a:  # read
                count = at_stack(2)
                chunk = current[cursor:cursor+count]
                if len(chunk) != count:
                    raise ValueError("Truncated DOS slot preview")
                c.mem_write(DATA+at_stack(1), chunk)
                cursor += count
                result = count
            elif offset != 0x174c:  # close; other calls run the original C library
                return
        elif (segment, offset) not in ((0x1a7, 0x26a), (0x1a7, 0x252), (0x860, 0x2577)):
            return
        c.reg_write(UC_X86_REG_AX, result)
        c.reg_write(UC_X86_REG_IP, address-CODE+size)

    cpu.hook_add(UC_HOOK_CODE, trace)
    cpu.emu_start(CODE+(0x368 if writing else 0), 0x90000, count=200000)
    if rows is None:
        raise ValueError("DOS did not reach the slot chooser")
    return rows


def compare_slot_menus(image, overlay, saves, imported):
    locale = json.loads(Path("assets/data/locales/en.json").read_text(encoding="utf8"))["messages"]

    def compare(files, states, writing):
        native = slot_menu(image, overlay, files, writing)
        title = locale["setup.save_file" if writing else "setup.load_file"]
        if native[0][1:] != title:
            raise ValueError(f"DOS file chooser title differs: {native[0]}")
        rows = []
        for i in range(4 if writing else 10):
            if i not in states:
                rows.append(locale["setup.empty_file"])
                continue
            state = states[i]
            setup = state["setup"]
            year = int(state["year"])
            rows.append(locale["setup.saved_file"].format(rank=locale[f"fame.title.{setup['difficulty']}"],
                leader=setup["leader"], tribe=setup["tribe"], year=abs(year), era=locale["era.bc" if year<0 else "era.ad"]))
        if [row.removeprefix(" ") for row in native[1:]] != rows:
            raise ValueError(f"DOS file chooser rows differ: {native[1:]} versus {rows}")

    compare(saves, imported, False)
    compare(saves, imported, True)
    # Exercise every title and an empty slot using the same read-only header.
    sample = next(iter(saves))
    levels = {i: saves[sample][:10]+struct.pack("<H", i)+saves[sample][12:] for i in range(5)}
    states = {i: dict(imported[sample], setup=dict(imported[sample]["setup"], difficulty=i)) for i in levels}
    compare(levels, states, False)
    print("DOS Load and Save menus matched: 10 load rows, 4 save rows, empty slots and all five ruler titles")


def native_load(cpu, code, save):
    cpu.mem_write(CODE, code)
    # Transfer each native buffer from the read-only file at the driver's I/O boundary.
    for addr in (0xf65, 0xed2):
        cpu.mem_write(CODE+addr, b"\xcb")
    cursor, fields = 0, {}
    def transfer(c, address, size, unused):
        nonlocal cursor
        if address == 0x90000:
            c.emu_stop()
        elif address in (CODE+0xf65, CODE+0xed2):
            stack = DATA+c.reg_read(UC_X86_REG_SP)+4
            dest = word(c, stack)
            far = address == CODE+0xed2
            dest += 16*word(c, stack+2) if far else DATA
            count = word(c, stack+(4 if far else 2))
            if count == 0 or cursor+count > len(save):
                raise ValueError("DOS transfer exceeds supplied SVE")
            c.mem_write(dest, save[cursor:cursor+count])
            fields[cursor] = dest
            cursor += count
    hook = cpu.hook_add(UC_HOOK_CODE, transfer)
    cpu.reg_write(UC_X86_REG_SP, 0xd000)
    put(cpu, DATA+0xd000, 0)
    put(cpu, DATA+0xd002, 0x9000)
    cpu.emu_start(CODE+0x9e4, 0xfffff, count=3000)
    cpu.hook_del(hook)
    if cursor != len(save):
        raise ValueError(f"DOS consumed {cursor} of {len(save)} bytes")
    return fields


def native_history(cpu, code, fields):
    cpu.mem_write(CODE, code)
    log = fields[0x7672]
    put(cpu, DATA+0x63b2, (log-0x175c)//16)
    put(cpu, DATA+0x678c, 0)
    cpu.reg_write(UC_X86_REG_CS, CODE//16)
    cpu.reg_write(UC_X86_REG_SP, 0xd000)
    cpu.reg_write(UC_X86_REG_BP, 0xe000)
    # Run the dispatch, payload reads, calendar and switches. Omit drawing, string
    # output and replay animation, which contribute no bytes to the input cursor.
    callbacks = (0x8a3,0x9dc,0xa22,0xa64,0xac8,0xc30,0xd5d,0xdde,0xf79)
    for address in callbacks:
        cpu.mem_write(CODE+address, b"\xcb")
    events, start = [], 0
    def trace(c, address, size, unused):
        nonlocal start
        ip = address-CODE
        if ip == 0x83d:
            c.emu_stop()
        elif ip == 0x1a1:
            start = word(c, DATA+0xe000-2)
        elif ip == 0x1e5:
            turn = word(c, DATA+0xe000-0x24)
            kind = word(c, DATA+0xe000-6)
            year = struct.unpack("<h", struct.pack("<H", c.reg_read(UC_X86_REG_AX)))[0]
            events.append((kind, turn, year, start))
        elif c.mem_read(address, 1)[0] == 0x9a:
            c.reg_write(UC_X86_REG_IP, ip+size)
    hook = cpu.hook_add(UC_HOOK_CODE, trace)
    cpu.emu_start(CODE+0x191, 0xfffff, count=1500000)
    cpu.hook_del(hook)
    if cpu.reg_read(UC_X86_REG_IP) != 0x83d or word(cpu, DATA+0xe000-2) != word(cpu, fields[0x7670]):
        raise ValueError("DOS did not finish the replay")
    return events


def retirement_turn(cpu, image):
    # The menu changes the end flag. The owner dispatcher tests it before the calendar advances.
    cpu.mem_write(0,image[:0x23740])
    put(cpu,DATA+0xeb68,0)
    put(cpu,DATA+cpu.reg_read(UC_X86_REG_BP)-6,7)  # The Game menu's Retire row.
    cpu.reg_write(UC_X86_REG_CS,0x1c9d)
    cpu.emu_start(0x1cae2,0x1cbb2,count=40)
    if cpu.reg_read(UC_X86_REG_IP)!=0x1e2 or word(cpu,DATA+0xeb68)!=2:
        raise ValueError("DOS did not accept voluntary retirement")
    cpu.reg_write(UC_X86_REG_CS,0)
    cpu.emu_start(0x25ba,0x25d2,count=20)
    if cpu.reg_read(UC_X86_REG_IP)!=0x25d2:
        raise ValueError("DOS failed to enter the ending")
    return word(cpu,DATA+0x90f2)


def compare(image, modules, sve, imported, calendar):
    cpu = Uc(UC_ARCH_X86, UC_MODE_16)
    cpu.mem_map(0, 0x100000)
    cpu.mem_write(DATA, image[0x2a1b0:][:65536])
    for reg, val in [(UC_X86_REG_CS, CODE//16),(UC_X86_REG_DS, DATA//16),(UC_X86_REG_SS, DATA//16)]:
        cpu.reg_write(reg, val)
    fields = native_load(cpu, modules[11], sve)
    # The root dispatcher resumes the human input phase before accepting Retire or F9.
    cpu.mem_write(0x258c, image[0x258c:0x2597])
    cpu.reg_write(UC_X86_REG_CS, 0)
    cpu.emu_start(0x258c, 0x2597, count=8)
    if cpu.reg_read(UC_X86_REG_IP) != 0x2597 or word(cpu, fields[0x93ba]) != int(imported["peace_turns"]):
        raise ValueError("The resumed DOS peace clock differs")
    events = native_history(cpu, modules[9], fields)
    rows = imported["campaign_history"]["events"]
    kinds = {1:"found",2:"war",3:"peace",5:"discovery",6:"first_unit",8:"government",
             9:"capture",10:"wonder",11:"census",12:"standings",13:"elimination"}
    if len(rows) != len(events):
        raise ValueError(f"{len(rows)} imported events for {len(events)} DOS events")
    for row, (tag, turn, year, start) in zip(rows, events):
        kind = kinds[tag]
        payload = sve[0x7672+start+2:]
        if tag in (1,9) and payload[0] == 255:
            kind = "destroy"
        if (row["kind"], int(row["turn"])) != (kind, turn):
            raise ValueError(f"Replay differs at byte {start}, {year}: {row}")
        displayed = calendar["initial_year"]
        previous = 0
        for end, step in calendar["calendar"]:
            displayed += (min(turn,end)-previous)*step
            if turn <= end:
                break
            previous = end
        if turn > calendar["calendar"][-1][0]:
            displayed += turn-calendar["calendar"][-1][0]
        if displayed != year:
            raise ValueError(f"Replay calendar differs on turn {turn}: {displayed}, DOS {year}")
        if tag in (1,9) and (row["x"], row["y"]) != (payload[2],payload[3]):
            raise ValueError("Replay city moved")
        if tag == 11 and (int(row["cities"]),int(row["population"])) != (payload[0],10000*int.from_bytes(payload[1:3],"big")):
            raise ValueError("Replay census differs")
    return len(fields), len(events), retirement_turn(cpu,image)


def compare_report_frames(game, installation, slot, frames):
    with tempfile.TemporaryDirectory(prefix="dos-reports-", dir="build") as name:
        directory = Path(name).resolve().relative_to(Path.cwd())
        for report, expected in frames.items():
            capture = directory / (report + ".bmp")
            subprocess.run([str(game.resolve()), "--resources", str(installation.resolve()), "--dos-slot", str(slot),
                            "--report", report, "--smoke-test", "--capture", str(capture), "--save-dir", str(directory)],
                           env=dict(os.environ, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy"), check=True)
            if report_frame_digest(capture) != expected:
                raise ValueError(f"Complete {report} screen differs in slot {slot}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("installation", type=Path)
    parser.add_argument("test_program", type=Path)
    parser.add_argument("--game", type=Path, help="Replay the retirement order in the built game at every checkpoint")
    parser.add_argument("--file-ui", type=Path, help="Compare the original file screens using firstdawn_startup_ui_tests and the recorded slots")
    args = parser.parse_args()
    raw = (args.installation/"CIV.EXE").read_bytes()
    if hashlib.sha256(raw).hexdigest() != SUPPORTED_SHA256:
        raise ValueError("Unsupported DOS executable")
    image, modules = unpack_exepack(raw), overlays(raw)
    calendar = json.loads(Path("assets/data/game.json").read_text(encoding="utf8"))["historical_replay"]
    inventory = json.loads(Path("docs/parity.json").read_text(encoding="utf8"))
    reference = json.loads(Path("tests/fixtures/dos_reference.json").read_text(encoding="utf8"))
    scores = {row["sve_sha256"]: row for row in reference["campaign_scores"]}
    anchors = check_module_anchors(image, modules, inventory["native_modules"])
    print(f"{anchors} confirmed overlay references")
    total = count = 0
    saves, imported = {}, {}
    with tempfile.TemporaryDirectory(prefix="dos-campaigns-", dir="build") as temporary:
        name = Path(temporary).resolve().relative_to(Path.cwd())
        subprocess.run([str(args.test_program.resolve()),str(args.installation.resolve()),str(name)],check=True)
        for file in sorted(name.glob("slot-*.json")):
            slot = int(file.stem.split("-")[1])
            saved = json.loads(file.read_text(encoding="utf8"))
            saved = saved.get("payload",saved)
            saves[slot] = (args.installation/f"CIVIL{slot}.SVE").read_bytes()
            imported[slot] = saved
            buffers, events, retired = compare(image,modules,saves[slot],saved,calendar)
            if args.game:
                outcome = subprocess.run([str(args.game.resolve()),"--resources",str(args.installation.resolve()),
                    "--dos-slot",str(slot),"--simulate","tests/scenarios/dos_retirement.json","--save-dir",name],
                    check=True,capture_output=True,text=True)
                match = re.search(r"Simulation passed: turn (\d+), .*?, retired score (\d+), rating (\d+)%",outcome.stdout)
                if not match or int(match[1])!=retired:
                    raise ValueError(f"FirstDawn and DOS disagree at retirement in slot {slot}: {outcome.stdout}")
                score = scores.get(hashlib.sha256(saves[slot]).hexdigest())
                if score and hashlib.sha256((args.installation/f"CIVIL{slot}.MAP").read_bytes()).hexdigest() == score["map_sha256"]:
                    if tuple(map(int, match.groups())) != (score["turn"], score["points"], score["rating"]):
                        raise ValueError(f"Recorded retirement score differs in slot {slot}: {outcome.stdout}")
                    compare_report_frames(args.game, args.installation, slot, score["report_frames"])
                    print(f"Slot {slot}: {score['points']} points, {score['rating']}% and "
                          f"{len(score['report_frames'])} complete 64,000-pixel reports matched")
            print(f"Slot {slot}: {buffers} native transfers, {events} replay entries, retirement on turn {retired}")
            count += 1
            total += events
    if not count:
        raise ValueError("No supported campaign pairs")
    compare_slot_menus(image, modules[11], saves, imported)
    if args.file_ui:
        fixture = reference["file_screens"]
        state_set = b"".join(saves[i] for i in sorted(saves))
        if hashlib.sha256(state_set).hexdigest() != fixture["slots_sha256"]:
            raise ValueError("File screen comparison requires the recorded ten DOS checkpoints")
        with tempfile.TemporaryDirectory(prefix="dos-file-screens-", dir="build") as directory:
            subprocess.run([str(args.file_ui.resolve()), str(args.installation.resolve()), directory], check=True)
            for name, expected in fixture["frames"].items():
                if report_frame_digest(Path(directory) / (name + ".bmp")) != expected:
                    raise ValueError(f"Complete DOS file screen differs: {name}")
        print(f"{len(fixture['frames'])} complete DOS file screens matched")
    if args.game:
        with tempfile.TemporaryDirectory(prefix="dos-new-games-", dir="build") as temporary:
            directory = Path(temporary).resolve().relative_to(Path.cwd())
            campaigns = [("romans", 25616, 2, 7, "earth_rome_retirement"), ("russians", 26258, 4, 3, "earth_russian_defeat")]
            for tribe, seed, difficulty, count_civs, replay in campaigns:
                subprocess.run([str(args.game.resolve()), "--resources", str(args.installation.resolve()),
                    "--earth", "--seed", str(seed), "--civilization", tribe, "--civilizations", str(count_civs),
                    "--difficulty", str(difficulty), "--simulate", f"tests/scenarios/{replay}.json",
                    "--save-dir", directory], check=True)
        print("Two fresh Earth games matched their DOS capitals, treasury and retirement or defeat")
    print(f"{count} DOS campaigns, {total} matched historical events")

if __name__ == "__main__":
    main()
