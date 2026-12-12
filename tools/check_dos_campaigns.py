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


def compare_settlement_sites(cpu, image, imported, fields):
    """Run the original per-owner planning reset after its own save dispatcher."""
    cpu.mem_write(0x191f2, image[0x191f2:0x19442])
    state = cpu.context_save()
    owners = {p["slot"]: p["owner"] for p in imported["setup"]["participants"]}
    slots = {row["owner"]: row["slots"] for row in imported.get("settlement_sites", [])}
    priority = imported["rules"]["rival_missions"]["settlement_sites"]["priority"]
    count = 0
    for slot in range(8):
        cpu.reg_write(UC_X86_REG_CS, 0x15da)
        cpu.reg_write(UC_X86_REG_SP, 0xd000)
        cpu.mem_write(DATA+0xd000, struct.pack("<3H", 0, 0x9000, slot))
        cpu.emu_start(0x191f2, 0x90000, count=200000)
        if cpu.reg_read(UC_X86_REG_CS) != 0x9000:
            raise ValueError("DOS did not finish restoring the rival mission list")
        if slot not in owners or not owners[slot] or not word(cpu, fields[12]) & (1 << slot):
            continue
        stored = slots.get(owners[slot], [])
        # Holes matter because a new sighting can enter before a later occupied slot.
        disk = []
        for i in range(16):
            index = 16*slot+i
            role, weight, x, y = (cpu.mem_read(fields[at]+index, 1)[0] for at in (0x6660,0x66e0,0x6760,0x67e0))
            disk.append(([x,y] if role==0 else "cleared") if weight else None)
        while disk and disk[-1] is None:
            disk.pop()
        if disk != stored:
            raise ValueError(f"Remembered settlement slots differ for civilization {slot}")
        targets = []
        for i in range(32):
            index = 32*slot+i
            role, weight, x, y = (cpu.mem_read(DATA+at+index, 1)[0] for at in (0xf1e2,0xc1de,0xf4b8,0xf6b8))
            if role==0 and weight:
                targets.append((x,y,weight))
        expected = list(dict.fromkeys((p[0],p[1],priority) for p in stored if isinstance(p,list)))
        if targets != expected:
            raise ValueError(f"Settlement missions differ for civilization {slot}")
        count += len(targets)
    cpu.context_restore(state)
    return count


def compare_site_insertions(image, cases):
    # The far call dispatches site_shift itself. Keep the original weight of
    # previously cleared entries to exercise its conditional copy.
    cpu = Uc(UC_ARCH_X86, UC_MODE_16)
    cpu.mem_map(0, 0x100000)
    cpu.mem_write(0, image[:0x23740])
    cpu.reg_write(UC_X86_REG_DS, DATA//16)
    cpu.reg_write(UC_X86_REG_SS, DATA//16)
    slot = 3
    arrays = [DATA+offset+16*slot for offset in (0xe68e,0xf438,0xeb8c,0xed42)]
    for case in cases:
        before = case["before"]
        for i in range(16):
            site = before[i] if i < len(before) else None
            active = isinstance(site,list)
            for base, value in zip(arrays, (0 if active else 255, 2 if site is not None else 0,
                                           *(site if active else (0,0)))):
                cpu.mem_write(base+i, bytes([value]))
        cpu.mem_write(DATA+0xd000, struct.pack("<7H", 0,0x9000,slot,8,10,0,2))
        cpu.reg_write(UC_X86_REG_CS, 0x15da)
        cpu.reg_write(UC_X86_REG_SP, 0xd000)
        cpu.emu_start(0x1946c, 0x90000, count=40000)
        if cpu.reg_read(UC_X86_REG_CS) != 0x9000:
            raise ValueError("DOS did not finish inserting a settlement site")
        result = []
        for i in range(16):
            role,weight,x,y = (cpu.mem_read(base+i,1)[0] for base in arrays)
            result.append(None if not weight else [x,y] if role==0 else "cleared")
        while result and result[-1] is None:
            result.pop()
        if result != case["after"]:
            raise ValueError(f"Original settlement insertion differs: {result}")


def compare_rival_city_rules(image, rules):
    cpu = Uc(UC_ARCH_X86, UC_MODE_16)
    cpu.mem_map(0, 0x100000)
    cpu.mem_write(0, image[:0x23740])
    cpu.mem_write(DATA, image[0x2a1b0:][:65536])
    for reg, value in ((UC_X86_REG_CS,0xd07),(UC_X86_REG_DS,DATA//16),(UC_X86_REG_SS,DATA//16),
                       (UC_X86_REG_BP,0xd000),(UC_X86_REG_SP,0xce00)):
        cpu.reg_write(reg,value)
    def put(offset, value):
        cpu.mem_write(DATA+offset,struct.pack("<H",value))
    put(0x64ca,2)
    put(0xe710,1)
    cpu.emu_start(0x133a3,0x13770,count=8)
    if cpu.reg_read(UC_X86_REG_IP)+0xd070 != 0x13770 or rules["rival_finances"]["building_maintenance"]:
        raise ValueError("Rival upkeep differs from the DOS city dispatcher")
    put(0xd006,0)
    put(0xd000-0x48,16)
    cpu.mem_write(DATA+0x7075,b"\xfd")  # Granary is improvement 3.
    cost = word(cpu, DATA+0xbb2+3*30)*16
    policy = rules["rival_production"]["disorder_purchase"]
    for disorder, stored, cash in ((0,10,40),(1,0,40),(1,10,40),(1,cost-1,40),(1,cost,80),(1,8,7)):
        cpu.mem_write(DATA+0x7072,bytes([disorder]))
        put(0x707a,stored)
        put(0xc0fa,cash)
        put(0xd000-0xca,0)
        cpu.emu_start(0xf474,0xf4f5,count=250)
        cpu.emu_start(0xf688,0xf6a8,count=32)
        bought = min(cash//policy["treasury_divisor"],cost-stored) if disorder and stored else 0
        if (word(cpu,DATA+0x707a),word(cpu,DATA+0xc0fa)) != (stored+bought,cash-bought*policy["gold_per_shield"]):
            raise ValueError("Rival disorder purchase differs from DOS")
    # The planning routine pushes the native advance number before has_tech.
    advance = struct.unpack_from("<H",image,0x16493)[0]
    at = 0x2a68a+22*advance
    native_name = image[at:at+20].split(b"\0",1)[0].decode("ascii").lower()
    if rules["rival_strategy"]["technology"].replace("_","") != native_name:
        raise ValueError(f"Rival overseas strategy requires {native_name} in DOS")


def campaign_turn(state):
    """Compare physical owners and roster slots across independently allocated game IDs."""
    owners = {p["owner"]:p["slot"] for p in state["setup"]["participants"]}
    towns = sorted(state["cities"],key=lambda c:int(c["planning_slot"]))
    city_slots = {c["id"]:int(c["planning_slot"]) for c in towns}
    money = {0:int(state["money"]), **{r["owner"]:int(r["money"]) for r in state["foreign_treasuries"]}}
    science = {0:int(state["research"]), **{r["owner"]:int(r["progress"]) for r in state["foreign_research"]}}
    return {
        "turn":int(state["turn"]), "year":int(state["year"]),
        "cities":[[owners[c["owner"]],c["name"],c["x"],c["y"],int(c["population"]),
                   int(c["food"])-int(c["food_deficit"]),int(c["shields"]),c["production"],int(c["local_trade"]),
                   c["labor"].get("retained_tiles",[])] for c in towns],
        "units":sorted([owners[u["owner"]],int(u["roster_slot"]),u["type"],u["x"],u["y"],u["activity"],
                        u["moves"],city_slots.get(u["home"],-1)] for u in state["units"]),
        "economy":sorted([slot,money[owner],science[owner]] for owner,slot in owners.items()),
        "population":sorted([owners[o],int(n)] for o,n in state["population_census"]),
        "ranks":state["power_rankings"], "power":state["power_history"][-1][1:],
    }


def compare_industrial_turn(directory, slot, save, map_file, recordings):
    pair = (hashlib.sha256(save).hexdigest(), hashlib.sha256(map_file.read_bytes()).hexdigest())
    by_source = {(r["sve_sha256"],r["map_sha256"]):r for r in recordings}
    row = by_source.get(pair)
    round_number = 0
    while row:
        round_number += 1
        state = json.loads((directory/f"turn-{round_number}-slot-{slot}.json").read_text(encoding="utf8"))
        state = state.get("payload",state)
        towns = sorted([int(c["planning_slot"]),int(c["population"]),int(c["food"])-int(c["food_deficit"]),
                        int(c["local_trade"])] for c in state["cities"] if not c["owner"])
        readings = dict(turn=int(state["turn"]),year=int(state["year"]),money=int(state["money"]),
                        research=int(state["research"]),future=int(state["future_technologies"]),
                        ranks=state["power_rankings"],towns=towns)
        if round_number == 1:
            readings["world_harvest"] = sorted([int(c["planning_slot"]),int(c["population"]),
                int(c["food"])-int(c["food_deficit"])] for c in state["cities"])
            if "treasuries" in row:
                balances = {r["owner"]:int(r["money"]) for r in state["foreign_treasuries"]}
                balances[0] = int(state["money"])
                readings["treasuries"] = sorted([p["slot"],balances.get(p["owner"],0)]
                                                for p in state["setup"]["participants"])
            if "world_trade" in row:
                readings["world_trade"] = sorted([int(c["planning_slot"]),int(c["local_trade"])]
                                                 for c in state["cities"])
            if "world_shields" in row:
                readings["world_shields"] = sorted([int(c["planning_slot"]),int(c["shields"])]
                                                   for c in state["cities"])
            if "aztec_armor" in row:
                aztecs = next(p["owner"] for p in state["setup"]["participants"] if p["slot"]==4)
                unit = next(u for u in state["units"] if u["owner"]==aztecs and int(u["roster_slot"])==12)
                readings["aztec_armor"] = [unit["x"],unit["y"]] if unit["type"]=="armor" else None
        for key,value in readings.items():
            if value != row[key]:
                raise ValueError(f'{row["year"]} industrial continuation differs in {key}: {value}')
        print(f'{row["year"]}: Russian treasury, science, Future Technology, ranks and {len(towns)} city ledgers matched')
        row = by_source[tuple(row["next_source"])] if "next_source" in row else None
    return round_number > 0


def compare_council(loaded, image, sve, path):
    # Enter the first half of the bilateral review. The native caller checks
    # the military recommendation, the Great Wall and the judge's government.
    cpu = Uc(UC_ARCH_X86, UC_MODE_16)
    cpu.mem_map(0, 0x100000)
    cpu.mem_write(0, image[:0x2a1b0])
    cpu.mem_write(DATA, bytes(loaded.mem_read(DATA,65536)))
    cpu.reg_write(UC_X86_REG_DS,DATA//16)
    cpu.reg_write(UC_X86_REG_SS,DATA//16)
    human, alive = word(cpu, DATA+0xe710), sve[12]
    rivals = [i for i in range(1,8) if i != human and alive & (1 << i)]
    pairs = {(a,b) for a in rivals for b in rivals if a != b}
    rows = path.read_text(encoding="ascii").splitlines()
    votes = {(a,b):vote for a,b,vote in (map(int,line.split()) for line in rows)}
    if set(votes) != pairs or len(rows) != len(pairs):
        raise ValueError("Council roster differs from the living DOS rivals")
    stop = cpu.hook_add(UC_HOOK_CODE, lambda c,*_: c.emu_stop(), begin=0x158ce, end=0x158ce)
    try:
        for (a,b), vote in votes.items():
            cpu.reg_write(UC_X86_REG_CS,0x14f6)
            cpu.reg_write(UC_X86_REG_BP,0xd000)
            cpu.reg_write(UC_X86_REG_SP,0xcff0)
            cpu.mem_write(DATA+0xd006,struct.pack("<HH",a,b))
            cpu.emu_start(0x157b3,0x157e6,count=3000)
            pc = 16*cpu.reg_read(UC_X86_REG_CS)+cpu.reg_read(UC_X86_REG_IP)
            if pc not in (0x157e6,0x158ce) or vote != int(pc==0x158ce):
                raise ValueError(f"Council vote {a} against {b} differs, game {vote}, DOS branch {pc:#x}")
    finally:
        cpu.hook_del(stop)
    return len(votes)


def loaded_campaign(image, modules, sve):
    cpu = Uc(UC_ARCH_X86, UC_MODE_16)
    cpu.mem_map(0, 0x100000)
    cpu.mem_write(DATA, image[0x2a1b0:][:65536])
    for reg, val in [(UC_X86_REG_CS, CODE//16),(UC_X86_REG_DS, DATA//16),(UC_X86_REG_SS, DATA//16)]:
        cpu.reg_write(reg, val)
    fields = native_load(cpu, modules[11], sve)
    return cpu, fields


def compare(image, modules, sve, imported, calendar, council):
    cpu, fields = loaded_campaign(image, modules, sve)
    for name,offset in (("dos_troop_census",0x6d8),("dos_military_power",0x718)):
        if list(map(int,imported[name])) != [word(cpu,fields[offset]+2*i) for i in range(8)]:
            raise ValueError(f"Incorrect native table {name}")
    votes = compare_council(cpu, image, sve, council)
    plans = imported["replacement_sites"]["dos_plans"]
    for slot in range(8):
        for rank in range(16):
            native = [word(cpu,fields[at]+2*(slot*16+rank)) for at in (0x548,0x788,0x888,0x988)]
            if [int(n) for n in plans[slot][rank]] != native:
                raise ValueError(f"DOS regional assessment differs in slot {slot}, rank {rank}")
    sites = compare_settlement_sites(cpu, image, imported, fields)
    # The root dispatcher resumes the human input phase before accepting Retire or F9.
    cpu.mem_write(0x258c, image[0x258c:0x2597])
    cpu.reg_write(UC_X86_REG_CS, 0)
    cpu.emu_start(0x258c, 0x2597, count=8)
    if cpu.reg_read(UC_X86_REG_IP) != 0x2597 or word(cpu, fields[0x93ba]) != int(imported["peace_turns"]):
        raise ValueError("The resumed DOS peace clock differs")
    events = native_history(cpu, modules[9], fields)
    compare_history(sve, imported, events, calendar)
    return len(fields), len(events), retirement_turn(cpu,image), sites, votes


def compare_history(sve, imported, events, calendar):
    history = imported["campaign_history"]
    rows = history["events"][:int(history["dos_entries"])]
    human = int.from_bytes(sve[2:4], "little")
    alternate = int.from_bytes(sve[0x93de:0x93e0], "little")
    rules = json.loads(Path("assets/data/rules.json").read_text(encoding="utf8"))
    ids = json.loads(Path("assets/data/dos_saves.json").read_text(encoding="utf8"))
    cities = {}

    def nation(slot):
        if slot == human:
            return imported["civilization"]
        if not slot:
            return "barbarians"
        return rules["competition"]["slots"][slot-1][(alternate >> slot) & 1]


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
        slot, detail = human, None
        if tag in (1,9):
            slot, name, x, y = payload[:4]
            if (row["x"],row["y"]) != (x,y):
                raise ValueError("Replay city moved")
            if slot == 255:
                slot = cities.pop((x,y),0)
            else:
                cities[x,y] = slot
            address = 0x6970 + 13*name
            detail = sve[address:address+13].split(b"\0",1)[0].decode("cp437").rstrip(" ")
        elif tag in (2,3):
            slot, detail = payload[0] >> 4, nation(payload[0] & 15)
        elif tag in (5,6,8,10):
            slot, index = payload[:2]
            if tag == 5:
                detail = rules["research"]["offer_selection"]["order"][index]
            elif tag == 10:
                detail = ids["buildings"][index+23]
            else:
                detail = ids["units" if tag == 6 else "governments"][index]
        elif tag == 11:
            if (int(row["cities"]),int(row["population"])) != (payload[0],10000*int.from_bytes(payload[1:3],"big")):
                raise ValueError("Replay census differs")
        elif tag == 12:
            order = [nation(n) for pair in payload[:4] for n in (pair >> 4,pair & 15) if n]
            if row["order"] != order:
                raise ValueError(f"Replay standings differ on turn {turn}")
        elif tag == 13:
            slot, victor = payload[:2]
            if victor:
                detail = nation(victor)
        if (row["slot"],row["nation"],row.get("detail","")) != (slot,nation(slot),detail or ""):
            raise ValueError(f"Replay payload differs on turn {turn}: {row}, expected {slot}, {nation(slot)}, {detail}")
        if tag == 13:
            alternate ^= 1 << slot


def advisor_fixture(save):
    """Build a playable crowded report fixture from the 1882 Russian checkpoint."""
    data = bytearray(save)
    human = int.from_bytes(data[2:4], "little")
    cities = {10, 13, 16, 17, 19, 21}
    positions = set()
    for city in cities:
        at = 0x1508 + 28 * city
        positions.add(tuple(data[at+4:at+6]))
        data[at+11] = human
    for owner in range(8):
        if owner == human:
            continue
        for slot in range(128):
            at = 0x26c0 + 12 * (128 * owner + slot)
            if data[at+3] == 255:
                continue
            if tuple(data[at+1:at+3]) in positions:
                data[at+3] = 255
            elif data[at+11] in cities:
                data[at+11] = 255
    for rival in (2, 3, 4, 5, 7):
        data[0x648 + 2 * (8 * human + rival)] |= 0x41
    data[0x26c0 + 12 * 128 * human] = 0
    return bytes(data)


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


def replay_dos_scenario(game, test_program, installation, slot, scenario, reference):
    with tempfile.TemporaryDirectory(prefix="dos-replay-", dir="build") as name:
        saves = Path(name).resolve()
        subprocess.run([str(game.resolve()), "--resources", str(installation.resolve()), "--dos-slot", str(slot),
                        "--simulate", str(scenario), "--save-dir", str(saves)], check=True)
        manifest = saves / "campaign.json"
        manifest.write_text(json.dumps([{"path": str(scenario), "dos_slot": slot}]), encoding="utf8")
        subprocess.run([str(test_program.resolve()), "--resume-scenarios", str(manifest), str(saves),
                        str(installation.resolve())], check=True)
        snapshot = json.loads((saves/"resume.json").read_text(encoding="utf8"))
        final = snapshot.get("payload",snapshot)
        image, modules, calendar = reference
        sve = (installation/f"CIVIL{slot}.SVE").read_bytes()
        cpu, fields = loaded_campaign(image, modules, sve)
        events = native_history(cpu, modules[9], fields)
        compare_history(sve, final, events, calendar)
        print(f"{scenario.stem}: {len(events)} DOS events intact through turn {final['turn']}")
        return final


def compare_flight(launch, arrival, strict):
    # The earlier save has the following years of rival decisions still to play.
    # The later save records their outcome in its historical log.
    first, last = (row["campaign_history"] for row in (launch, arrival))
    start, end = int(first["dos_entries"]), int(last["dos_entries"])
    if first["events"][:start] != last["events"][:start] or end <= start:
        raise ValueError("The two checkpoints do not share the launch history")
    original = last["events"][start:end]
    actual = first["events"][start:]
    # Both peace agreements, the change of government and the new settlement
    # were recorded on the same turn. Their order matters.
    if [event for event in actual if event["turn"]=="436"] != [event for event in original if event["turn"]=="436"]:
        raise ValueError("Diplomacy or settlement orders differ on the 1886 turn")
    if launch["turn"]!=arrival["turn"] or launch["outcome"]!=arrival["outcome"]:
        raise ValueError("Flight outcomes differ between launch and approach")
    print(f"Flight: {start} common historical events, {len(original)} further DOS events")
    for name, rows, other in (("DOS",original,actual),("FirstDawn",actual,original)):
        for event in rows:
            if event not in other:
                print(f"  {name} only: turn {event['turn']} {event['nation']} {event['kind']} {event.get('detail','')}")
    if strict and (original!=actual or launch["civilization_score"]!=arrival["civilization_score"]):
        raise ValueError("The full flight history or score breakdown differs from the DOS recording")


def compare_ending_boundary(game, test_program, source, map_file, sample, reference):
    state = bytearray(source)
    for offset,value in sample["header_words"]:
        struct.pack_into("<h",state,offset,value)
    if hashlib.sha256(state).hexdigest() != sample["sve_sha256"] or hashlib.sha256(map_file).hexdigest() != sample["map_sha256"]:
        raise ValueError(f'Incorrect DOS checkpoint for {sample["scenario"]}')
    with tempfile.TemporaryDirectory(prefix="dos-ending-",dir="build") as name:
        directory = Path(name).resolve()
        (directory/"CIVIL0.SVE").write_bytes(state)
        (directory/"CIVIL0.MAP").write_bytes(map_file)
        scenario = Path("tests/scenarios")/(sample["scenario"]+".json")
        replay_dos_scenario(game, test_program, directory, 0, scenario, reference)


def compare_last_capital(game, test_program, source, map_file, samples, reference):
    """Recreate the two recorded Babylon positions from the original Russian start."""
    state = bytearray(source)
    human, rival = 1, 2
    struct.pack_into("<h", state, 0, 450)
    struct.pack_into("<h", state, 8, 1900)
    for first, second in ((human, rival), (rival, human)):
        struct.pack_into("<h", state, 0x648 + 2 * (8 * first + second), 9)
    for slot in (0, 1, 4, 5):
        city = 0x1508 + 28 * slot
        state[city] = 0  # Remove the former capital's Palace.
        state[city + 11] = human
    state[0x1508 + 28 * 3 + 7] = 2  # Babylon survives occupation.
    # Put the Russian militia west of Babylon and remove the Mongol settler.
    unit = 0x26c0 + 128 * 12 * human
    state[unit:unit + 12] = bytes((0, 67, 37, 1, 3, 2, 255, 0, 255, 2, 255, 255))
    state[0x26c0 + 128 * 12 * 7 + 3] = 255
    struct.pack_into("<h", state, 0x158 + 2 * (28 * human + 1), 1)
    struct.pack_into("<h", state, 0x158 + 2 * (28 * 7), 0)
    for x in (67, 68):
        for y in (36, 37, 38):
            state[0x56c0 + x * 50 + y] |= 1 << human
    for sample in samples:
        compare_ending_boundary(game, test_program, state, map_file, sample, reference)


def compare_tacubaya_battle(image, launch, arrival, sample):
    """Run the original combat and RNG with the recorded tank, defender and city walls."""
    cpu = Uc(UC_ARCH_X86, UC_MODE_16)
    cpu.mem_map(0, 0x100000)
    cpu.mem_write(0, image)
    cpu.mem_write(DATA, image[0x2a1b0:])
    for reg in (UC_X86_REG_DS, UC_X86_REG_SS):
        cpu.reg_write(reg, DATA >> 4)
    attacker, armor, defender, rifle = 4, 12, 1, 18
    for source, owner, slot in ((arrival, attacker, armor), (launch, defender, rifle)):
        index = 12 * (128 * owner + slot)
        record = bytearray(source[0x26c0 + index:0x26cc + index])
        if owner == attacker:
            record[1:3] = bytes((54, 16))
            record[4] = 6
        cpu.mem_write(DATA + 0x90f4 + index, bytes(record))
    city_slot = 32
    town = 0x1508 + 28 * city_slot
    if tuple(launch[town+4:town+6]) != (55, 15):
        raise ValueError("Missing Tacubaya in the original launch position")
    cpu.mem_write(DATA + 0x706c + 28 * city_slot, launch[town:town+2])
    put(cpu, DATA + 0xe710, defender)
    put(cpu, DATA + 0x6b06, struct.unpack_from("<H", launch, 10)[0])
    # Supply the river, city tile and city slot to the resident map services.
    # Unit tables, strength, veteran and difficulty bonuses and both rolls run in CIV.EXE.
    map_calls = {0x1a1e2: 11, 0x1a211: 1, 0x1a316: 1, 0x1a331: city_slot}
    def lookup(machine, address, size, _):
        machine.reg_write(UC_X86_REG_AX, map_calls[address])
        machine.reg_write(UC_X86_REG_IP, address + size - 0x1a190)
    for address in map_calls:
        cpu.hook_add(UC_HOOK_CODE, lookup, begin=address, end=address)
    for seed, won in sample["rolls"]:
        cpu.mem_write(DATA + 0xd000, struct.pack("<7H", 0, 0, attacker, armor, defender, rifle, 1))
        cpu.mem_write(DATA + 0x5bda, struct.pack("<I", seed))
        cpu.reg_write(UC_X86_REG_SP, 0xd000)
        cpu.reg_write(UC_X86_REG_CS, 0x1a19)
        cpu.emu_start(0x1a19e, 0x1a4c5, count=10000)
        frame = DATA + cpu.reg_read(UC_X86_REG_BP)
        if (16 * cpu.reg_read(UC_X86_REG_CS) + cpu.reg_read(UC_X86_REG_IP) != 0x1a4c5 or
                [word(cpu, frame-0x10), word(cpu, frame-0x1a)] != sample["strengths"] or
                bool(word(cpu, frame-0x24)) != won):
            raise ValueError(f"DOS combat comparison failed at Tacubaya with RNG state {seed}")
    print(f'Tacubaya: native combat matched both strengths and {len(sample["rolls"])} battle outcomes')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("installation", type=Path)
    parser.add_argument("test_program", type=Path)
    parser.add_argument("--recorded-turns", type=Path, help="Also replay privately recorded intermediate DOS checkpoints")
    parser.add_argument("--recorded-flight", type=Path, help="Replay the original 1884 launch and 1892 pre-arrival checkpoints with --game")
    parser.add_argument("--game", type=Path, help="Replay the retirement order in the built game at every checkpoint")
    parser.add_argument("--file-ui", type=Path, help="Compare the original file screens using firstdawn_startup_ui_tests and the recorded slots")
    parser.add_argument("--advisors", type=Path, help="Compare paginated reports and embassy dossiers using firstdawn_information_tests")
    parser.add_argument("--strict-flight", action="store_true", help="Require identical flight histories and score components")
    args = parser.parse_args()
    if args.strict_flight and not args.recorded_flight:
        parser.error("--strict-flight requires --recorded-flight")
    raw = (args.installation/"CIV.EXE").read_bytes()
    if hashlib.sha256(raw).hexdigest() != SUPPORTED_SHA256:
        raise ValueError("Unsupported DOS executable")
    image, modules = unpack_exepack(raw), overlays(raw)
    calendar = json.loads(Path("assets/data/game.json").read_text(encoding="utf8"))["historical_replay"]
    inventory = json.loads(Path("docs/parity.json").read_text(encoding="utf8"))
    reference = json.loads(Path("tests/fixtures/dos_reference.json").read_text(encoding="utf8"))
    compare_rival_city_rules(image,json.loads(Path("assets/data/rules.json").read_text(encoding="utf8")))
    compare_site_insertions(image, reference["settlement_insertions"])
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
            compare_industrial_turn(name,slot,saves[slot],args.installation/f"CIVIL{slot}.MAP",reference["industrial_turns"])
            recording = reference["rival_turns"]
            if hashlib.sha256(saves[slot]).hexdigest()==recording["sve_sha256"] and hashlib.sha256(
                    (args.installation/f"CIVIL{slot}.MAP").read_bytes()).hexdigest()==recording["map_sha256"]:
                for n,expected in enumerate(recording["turns"],1):
                    actual = json.loads((name/f"turn-{n}-slot-{slot}.json").read_text(encoding="utf8"))
                    got = campaign_turn(actual.get("payload",actual))
                    for field,value in expected.items():
                        if got[field]!=value:
                            raise ValueError(f"Original rival turn {n} differs in {field}: {got[field]}")
                print(f"Slot {slot}: two recorded DOS turns matched for all seven civilizations")
            buffers, events, retired, sites, votes = compare(image,modules,saves[slot],saved,calendar,name/f"council-{slot}.txt")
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
            print(f"Slot {slot}: {buffers} native transfers, {sites} rival settlement targets, {votes} council votes, {events} replay entries, retirement on turn {retired}")
            count += 1
            total += events
    if not count:
        raise ValueError("No supported campaign pairs")
    compare_slot_menus(image, modules[11], saves, imported)
    if args.advisors:
        fixture = reference["advisor_pages"]
        slot = fixture["base_slot"]
        state = advisor_fixture(saves[slot])
        map_page = (args.installation / f"CIVIL{slot}.MAP").read_bytes()
        if hashlib.sha256(state).hexdigest() != fixture["sve_sha256"] or hashlib.sha256(map_page).hexdigest() != fixture["map_sha256"]:
            raise ValueError("Advisor comparison requires the recorded 1882 checkpoint")
        with tempfile.TemporaryDirectory(prefix="dos-advisors-", dir="build") as temporary:
            directory = Path(temporary).resolve().relative_to(Path.cwd())
            (directory / "CIVIL0.SVE").write_bytes(state)
            (directory / "CIVIL0.MAP").write_bytes(map_page)
            subprocess.run([str(args.advisors.resolve()), "--dos-advisors", str(args.installation.resolve()),
                            str(directory), str(directory)], check=True)
            for name, expected in fixture["frames"].items():
                if report_frame_digest(directory / (name + ".bmp")) != expected:
                    raise ValueError(f"Complete DOS advisor screen differs: {name}")
        print(f"{len(fixture['frames'])} complete paginated advisor and embassy frames matched")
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
    if args.recorded_turns:
        with tempfile.TemporaryDirectory(prefix="dos-continuations-", dir="build") as temporary:
            directory = Path(temporary)
            subprocess.run([str(args.test_program.resolve()),str(args.recorded_turns.resolve()),str(directory)],check=True)
            matched = 0
            for file in directory.glob("slot-*.json"):
                slot = int(file.stem.split("-")[1])
                source = args.recorded_turns/f"CIVIL{slot}"
                sve = source.with_suffix(".SVE").read_bytes()
                state = json.loads(file.read_text(encoding="utf8"))
                _,events,_,_,votes = compare(image,modules,sve,state.get("payload",state),calendar,directory/f"council-{slot}.txt")
                print(f"Industrial slot {slot}: {events} historical events and {votes} council votes matched")
                matched += compare_industrial_turn(directory,slot,sve,
                                                   source.with_suffix(".MAP"),reference["industrial_turns"])
            if matched != len(reference["industrial_turns"]):
                raise ValueError("Missing recorded industrial continuation checkpoints")
    native = image, modules, calendar
    if args.recorded_flight:
        if not args.game:
            parser.error("--recorded-flight requires --game")
        sources = {}
        for slot in range(10):
            base = args.recorded_flight/f"CIVIL{slot}"
            files = [base.with_suffix(ext) for ext in (".SVE", ".MAP")]
            if all(f.is_file() for f in files):
                sources[tuple(hashlib.sha256(f.read_bytes()).hexdigest() for f in files)] = slot
        flight_states, finals = {}, {}
        for checkpoint in reference["spaceflight_checkpoints"]:
            slot = sources.get((checkpoint["sve_sha256"],checkpoint["map_sha256"]))
            if slot is None:
                raise ValueError(f'Missing recorded {checkpoint["year"]} spaceflight checkpoint')
            base = args.recorded_flight/f"CIVIL{slot}"
            flight_states[checkpoint["year"]] = base.with_suffix(".SVE").read_bytes()
            scenario = Path("tests/scenarios")/(checkpoint["scenario"]+".json")
            finals[checkpoint["year"]] = replay_dos_scenario(args.game, args.test_program, args.recorded_flight, slot, scenario, native)
            if checkpoint["year"]==1892:
                compare_ending_boundary(args.game,args.test_program,flight_states[1892],
                                        base.with_suffix(".MAP").read_bytes(),reference["ending_boundaries"]["rival_arrival"],native)
        compare_tacubaya_battle(image,flight_states[1884],flight_states[1892],reference["tacubaya_combat"])
        compare_flight(finals[1884],finals[1892],args.strict_flight)
    if args.game and 0 in saves and hashlib.sha256(saves[0]).hexdigest()==reference["rival_turns"]["sve_sha256"]:
        map_file = (args.installation/"CIVIL0.MAP").read_bytes()
        compare_ending_boundary(args.game,args.test_program,saves[0],map_file,reference["ending_boundaries"]["calendar"],native)
        compare_last_capital(args.game,args.test_program,saves[0],map_file,reference["ending_boundaries"]["last_capital"],native)
    print(f"{count} DOS campaigns, {total} matched historical events")

if __name__ == "__main__":
    main()
