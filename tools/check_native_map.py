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
    count,branches,_=inspect_code(decoder,unpack_exepack(raw),root,entries,root_starts,references)
    print(f"{count} resident game functions, {branches} classified control transfers")


if __name__ == "__main__":
    main()
