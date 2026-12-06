"""Check the 475.01 control-flow inventory against a locally owned executable."""
import argparse
import hashlib
import json
import struct
from collections import Counter, defaultdict
from pathlib import Path

from capstone import Cs, CS_ARCH_X86, CS_MODE_16, CS_GRP_CALL, CS_GRP_IRET, CS_GRP_JUMP, CS_GRP_RET
from capstone.x86_const import X86_OP_IMM

from check_dos_campaigns import overlays
from read_civ1_tables import SUPPORTED_SHA256, unpack_exepack


def inspect_code(decoder, data, module, entry_points, root_starts, references):
    name = module.get("id","root")
    resident = name=="root"
    parts = module["modules"] if resident else [module]
    functions = [(int(a,16),int(b,16),owner,16*int(part.get("segment","0"),16))
                 for part in parts for a,b,owner,_ in part["functions"]]
    first = int(module["game_start"],16) if resident else 0
    stop = int(module["game_end"],16) if resident else module["code_end"]
    if functions[0][0] != first or functions[-1][1] != stop or any(
            prev[1]!=nxt[0] for prev,nxt in zip(functions,functions[1:])):
        raise ValueError(f"{name}: gaps in the routine boundaries")
    if not resident and (len(data)!=module["bytes"] or data[stop:] not in (b"", b"\x90")):
        raise ValueError(f"{name}: unclassified tail")
    switches = {int(k,16): (int(base,16), count) for k, (base, count) in module["switches"].items()}
    occupied = {}
    edges = Counter()
    starts = {row[0] for row in functions}
    visitor = module.get("stack_visitor",{})
    indirect = int(visitor["instruction"],16) if visitor else -1
    for start,end,owner,segment in functions:
        if end<=start or (not resident and data[end-1]!=0xcb):
            raise ValueError(f"{name}: unexpected return at {end:04x}")
        pending = [start]
        while pending:
            at = pending.pop()
            if not start <= at < end:
                raise ValueError(f"{name}:{at:04x} leaves the {start:04x} routine")
            if at in occupied:
                if occupied[at] != at:
                    raise ValueError(f"{name}: branch inside an instruction or table at {at:04x}")
                continue
            if data[at:at+2] == b"\xcd\x3f":
                child, target = struct.unpack_from("<BH", data, at+2)
                if (child, target) not in entry_points:
                    raise ValueError(f"{name}:{at:04x}: unknown overlay entry {child}:{target:04x}")
                size = 5
                edges[owner] += 1
                pending.append(at+size)
            else:
                ins = next(decoder.disasm(data[at:min(end,at+15)], at-segment, count=1), None)
                if ins is None:
                    raise ValueError(f"{name}:{at:04x}: undecodable instruction")
                size = ins.size
                jump = ins.group(CS_GRP_JUMP) or ins.mnemonic.startswith("loop")
                if jump or ins.group(CS_GRP_CALL):
                    edges[owner] += 1
                    if at in switches:
                        base, count = switches[at]
                        if ins.mnemonic != "jmp" or segment+ins.operands[0].mem.disp!=base or not start <= base < base+count*2 <= end:
                            raise ValueError(f"{name}:{at:04x}: inconsistent switch table")
                        for pos in range(base,base+2*count):
                            if pos in occupied:
                                raise ValueError(f"{name}:{pos:04x}: overlapping switch table")
                            occupied[pos] = -1
                        pending.extend(segment+target for target in struct.unpack_from(f"<{count}H", data, base))
                    elif at==indirect and ins.mnemonic=="lcall" and ins.op_str=="[bp + 0xa]":
                        pass  # All supplying call sites are checked below.
                    elif any(op.type != X86_OP_IMM for op in ins.operands):
                        raise ValueError(f"{name}:{at:04x}: unresolved {ins.mnemonic} {ins.op_str}")
                    elif ins.mnemonic in ("lcall","ljmp"):
                        target=16*ins.operands[0].imm+ins.operands[1].imm
                        if min(root_starts)<=target<0x20588 and target not in root_starts:
                            raise ValueError(f"{name}:{at:04x}: invalid resident target {target:05x}")
                        references[target].add((name,at))
                    else:
                        target=segment+ins.operands[0].imm
                        if not jump and resident:
                            references[target].add((name,at))
                        if jump or target not in starts:
                            pending.append(target)
                if not ins.group(CS_GRP_RET) and not ins.group(CS_GRP_IRET) and ins.mnemonic not in ("jmp", "ljmp"):
                    pending.append(at+size)
            for pos in range(at,at+size):
                if pos in occupied:
                    raise ValueError(f"{name}:{pos:04x}: overlapping instructions")
                occupied[pos] = at
    unused = set(range(first,stop))-occupied.keys()
    declared = {pos for span in module.get("unreachable",[]) + module.get("literals",[])
                for pos in range(int(span[0],16),int(span[1],16))}
    if resident:
        # The compiler inserts single-byte alignment NOPs after some far returns.
        unused={pos for pos in unused if data[pos]!=0x90}
        callers=visitor["callers"]
        if references[int(visitor["entry"],16)]!={("root",int(p,16)) for p in callers}:
            raise ValueError("Unclassified caller of the resident stack visitor")
        for p,(load,target) in callers.items():
            at=int(load,16)
            off,seg=struct.unpack_from("<HxH",data,at+1)
            if (occupied.get(at)!=at or data[at]!=0xb8 or data[at+3]!=0xba or
                    data[at+6:at+8]!=b"\x52\x50" or off+16*seg!=int(target,16) or int(target,16) not in starts):
                raise ValueError(f"Invalid stack callback supplied at {p}")
    if unused!=declared:
        raise ValueError(f"{name}: unclassified or reachable bytes in the dead-code inventory")
    return len(functions), sum(edges.values()), unused


def inspect_services(decoder, raw, image, catalog, references, game_entries, overlays, requirements):
    regions = [(int(a,16), int(b,16), owner) for a,b,owner,_ in catalog["image_regions"]]
    cursor = 0
    for start,stop,owner in regions:
        if start != cursor or not start < stop <= len(image) or owner not in requirements | {"data","runtime","overlay-window"}:
            raise ValueError(f"Invalid resident image region at {start:05x}")
        cursor = stop
    if cursor != len(image):
        raise ValueError("Missing resident image tail")
    window, end = next((a,b) for a,b,o in regions if o == "overlay-window")
    if any(image[window:end]) or any(row["bytes"] > end-window for row in overlays):
        raise ValueError("Invalid shared overlay window")
    for start,stop,owner in regions:
        if start in (0x20588,0x23871) and any(image[start:stop]):
            raise ValueError("Unexpected code in resident alignment")

    system_targets = {addr for addr in references if addr not in game_entries}
    if system_targets != {int(s,16) for s in catalog["game_imports"]}:
        raise ValueError("Resident service imports differ")
    header = struct.unpack_from("<14H", raw)
    stub = 16*(header[4]+header[11])
    ip,cs = struct.unpack_from("<HH",raw,stub)
    root_end = (header[2]-1)*512+(header[1] or 512)
    marker = b"Packed file is corrupt"
    cursor = raw.index(marker,stub,root_end)+len(marker)
    link_segments = {0,cs,window//16} | {a//16 for a,_,_ in regions if a >= end}
    link_segments.update(int(s,16) for s in catalog["resident_segments"])
    fixups = set()
    for bank in range(16):
        count = struct.unpack_from("<H",raw,cursor)[0]
        cursor += 2
        if cursor+2*count > root_end:
            raise ValueError("Truncated EXEPACK relocation block")
        for offset in struct.unpack_from(f"<{count}H",raw,cursor):
            pos = bank*65536+offset
            if pos in fixups or pos+2 > len(image) or struct.unpack_from("<H",image,pos)[0] not in link_segments:
                raise ValueError(f"Unclassified segment relocation at {pos:05x}")
            fixups.add(pos)
        cursor += 2*count
    pending = list(system_targets) + [cs*16+ip] + [int(s,16) for s in catalog["entry_points"]]
    bound = dict(catalog["device_slots"])
    driver_calls = set()
    for slot in range(111):
        pos = 0x75f+7*slot
        record = image[pos:pos+7]
        if not any(record):
            if slot in bound:
                raise ValueError(f"Named empty driver slot {slot}")
            continue
        if not bound.get(slot):
            raise ValueError(f"Unclassified driver slot {slot}")
        if record == b"\0\0\xea\0\0\0\0":
            pending.append(pos+2)
        elif record[0] == 0xe8 and pos+3+struct.unpack_from("<h",record,1)[0] == 0x724 and not any(record[3:]):
            driver_calls.add(pos)
            pending.append(pos)
        else:
            raise ValueError(f"Invalid device dispatch slot {slot}")

    indirect = {int(s,16):(op,arg) for s,op,arg,why in catalog["indirect_transfers"] if why}
    tables = {int(s,16):(int(a,16),n) for s,(a,n) in catalog["runtime_switches"].items()}
    terminal = {int(s,16) for s in catalog["nonreturning"]}
    found_indirect, callbacks, seen, occupied = set(), set(), set(), {}
    while pending:
        pos = pending.pop()
        if pos in seen:
            continue
        if pos in game_entries:
            callbacks.add(pos)
            continue
        if not (0 <= pos < 0x181c or 0x20598 <= pos < 0x23871) or pos in occupied:
            raise ValueError(f"Service flow reaches data or an instruction interior at {pos:05x}")
        base = 0 if pos < 0x181c else 0x20580
        ins = next(decoder.disasm(image[pos:pos+15],pos-base,count=1),None)
        if ins is None or any(p in occupied for p in range(pos,pos+ins.size)):
            raise ValueError(f"Invalid service instruction at {pos:05x}")
        seen.add(pos)
        for p in range(pos,pos+ins.size):
            occupied[p] = pos
        jump = ins.group(CS_GRP_JUMP) or ins.mnemonic.startswith("loop")
        if jump or ins.group(CS_GRP_CALL):
            if any(op.type != X86_OP_IMM for op in ins.operands):
                if indirect.get(pos) != (ins.mnemonic,ins.op_str):
                    raise ValueError(f"Unclassified service callback at {pos:05x}")
                found_indirect.add(pos)
                if pos in tables:
                    table,count = tables[pos]
                    if base+ins.operands[0].mem.disp != table:
                        raise ValueError("Runtime dispatch table moved")
                    pending.extend(base+t for t in struct.unpack_from(f"<{count}H",image,table))
            elif ins.mnemonic in ("lcall","ljmp"):
                target = 16*ins.operands[0].imm+ins.operands[1].imm
                # The IRQ chain and deferred device targets are written at runtime.
                if target or pos >= 0xa68:
                    pending.append(target)
            else:
                pending.append(base+(ins.operands[0].imm & 0xffff))
        if pos not in terminal and pos not in driver_calls and not ins.group(CS_GRP_RET) and not ins.group(CS_GRP_IRET) and ins.mnemonic not in ("jmp","ljmp","hlt"):
            pending.append(pos+ins.size)
    # The picture reader receives one of two far callbacks from resident file I/O.
    for setter in (0x20094,0x200fc,0x20133):
        offset, segment = struct.unpack_from("<H", image,setter+4)[0], struct.unpack_from("<H",image,setter+10)[0]
        if image[setter:setter+4] != b"\xc7\x06\x3a\xe8" or image[setter+6:setter+10] != b"\xc7\x06\x3c\xe8":
            raise ValueError("Invalid picture stream callback assignment")
        callbacks.add(16*segment+offset)
    if found_indirect != set(indirect) or callbacks != {int(s,16) for s in catalog["game_callbacks"]} or not callbacks <= game_entries:
        raise ValueError("Resident callback census differs")
    print(f"Resident services: {len(system_targets)} game imports, {len(bound)} device slots, "
          f"{len(seen)} reachable instructions and {len(indirect)} classified indirect transfers")
    print(f"Resident image: {len(regions)} contiguous regions, {len(image)} bytes and {len(fixups)} segment relocations")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("installation", type=Path)
    args = parser.parse_args()
    raw = (args.installation/"CIV.EXE").read_bytes()
    if hashlib.sha256(raw).hexdigest() != SUPPORTED_SHA256:
        raise ValueError("Unknown DOS executable")
    images = overlays(raw)
    native = json.loads(Path("docs/native_map.json").read_text(encoding="utf8"))
    catalog = native["overlays"]
    root = native["root"]
    root_starts={int(row[0],16) for part in root["modules"] for row in part["functions"]}
    references=defaultdict(set)
    entries = {(i, int(row[0],16)) for i, module in enumerate(catalog, 1) for row in module["functions"]}
    requirements = {row["id"] for row in json.loads(Path("docs/parity.json").read_text(encoding="utf8"))["requirements"]}
    decoder = Cs(CS_ARCH_X86, CS_MODE_16)
    decoder.detail = True
    functions = edges = 0
    for i, module in enumerate(catalog, 1):
        if module["id"] != f"overlay-{i:02}" or any(row[2] not in requirements for row in module["functions"]):
            raise ValueError("Incorrect module or requirement")
        count, branches, unused = inspect_code(decoder,images[i],module,entries,root_starts,references)
        functions += count
        edges += branches
        print(f"{module['id']}: {count} functions, {branches} transfers, {len(unused)} unreachable bytes")
    print(f"{functions} overlay functions, {edges} classified control transfers")
    image=unpack_exepack(raw)
    count,branches,_=inspect_code(decoder,image,root,entries,root_starts,references)
    print(f"{count} resident game functions, {branches} classified control transfers")
    inspect_services(decoder,raw,image,native["services"],references,root_starts,catalog,requirements)


if __name__ == "__main__":
    main()
