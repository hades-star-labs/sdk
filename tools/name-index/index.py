"""Writes the name index the runtime layer loads at start: every type's MethodTable, every method with a known code
address, every field's offset or static cell, every int constant, and the runtime helpers, each found by name or by
what it does (resolve.py, runtime_finders.py), so the tool holds no address of any build. Local tooling only; the index is
written to the stage beside the library, never published.

Usage: python3 -I index.py <library> <out.tsv>

Lines, tab-separated, addresses as virtual addresses in the library (hex):
  T  <MethodTable>  <type>
  M  <code>  <static 0/1>  <type>  <name>  <parameter types, comma-joined>  <return type>
  F  <type>  <name>  instance  <offset from the object's start>  <field type>
  F  <type>  <name>  <gc-static|thread-static>  <base pointer cell>  <offset>  <field type>
  F  <type>  <name>  nongc-static  <the field's own address>  0  <field type>
  C  <type>  <name>  <int value>
  G  <generic instantiation or array type>  <MethodTable>  <its empty _items array, for a List`1, else 0>
     [<the List`1(int capacity) constructor the game runs on a new one, where no empty array is known>]
  H  <helper>  <address>
  S  <type>  <its non-GC statics base, the static constructor's context 8 before it>   for a class whose static
                                                       constructor the game checks for (ClassName::Initialise)
  D  <type>  <name>  <parameter types, comma-joined>   a method the metadata declares (compiled or not), so a name
                                                       by parameter count that several overloads share is refused
                                                       even where the compiler kept one, and one never compiled is
                                                       told from one that does not exist
"""
import bisect
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from constructors import constructor_after_new  # noqa: E402
from metadata import (Reader, _type_name, external, field_map, invoke_map, method_addresses, offset,  # noqa: E402
                      owner_name, signature, signature_params, untyped)
from resolve import Resolver  # noqa: E402
from runtime_finders import find_all, new_array, Code  # noqa: E402

CONSTANT_INT32 = 0x11


def signed(reader, at):
    value, after = reader.unsigned(at)
    width = (after - at) * 7 if after - at < 5 else 32
    if after - at < 5 and value & (1 << (width - 1)):
        value -= 1 << width
    elif after - at == 5 and value & 0x80000000:
        value -= 1 << 32
    return value


def field_type(md, f):
    """A field's type, from its FieldSignature (Type, an untyped handle)."""
    try:
        rd, at = md.r, offset(f)
        _, at = rd.unsigned(at)
        _, at = rd.unsigned(at)
        signature_handle, at = rd.unsigned(at)
        type_handle, _ = rd.unsigned(signature_handle)
        return _type_name(md, type_handle)
    except Exception:
        return "?"


def parameter_list(text):
    """The index's comma-joined parameter types, split where the commas are not inside a generic's brackets."""
    params, depth, at = [], 0, 0
    for i, c in enumerate(text):
        depth += c == "<"
        depth -= c == ">"
        if c == "," and depth == 0:
            params.append(text[at:i])
            at = i + 1
    if text:
        params.append(text[at:])
    return params


def instantiations(r, methods, instance_fields, helpers):
    """Generic instantiations (List`1<Logic.LogicGameObject>, ...), which no TypeMap lists, by where constructors put
    a new one: the MethodTable into x0, RhpNewFast, maybe its _items set to the empty array (List<T>'s constructor
    inlined), then a barriered store at an offset of `this` (x19), whose field's declared type names it.
    {type: (MethodTable, empty items or 0)}; a type seen with two MethodTables is left out."""
    aot = r.aot
    starts = [a for a, _ in methods]
    new_fast, assign = helpers["RhpNewFast"], helpers["RhpAssignRef"]
    new_array = helpers["RhpNewArray"]
    found, clashes = {}, set()
    for section in (".text", "__managedcode"):
        if section not in aot.sections:
            continue
        start, _, size, _ = aot.sections[section]
        blob = aot.data[aot.offset(start):aot.offset(start) + size // 4 * 4]
        words = [w for (w,) in struct.iter_unpack("<I", blob)]

        def bl_target(i):
            w = words[i]
            if w & 0xFC000000 != 0x94000000:
                return None
            imm = w & 0x3FFFFFF
            if imm & (1 << 25):
                imm -= 1 << 26
            return start + 4 * i + 4 * imm

        def address_into(i, reg):
            """adrp reg; add reg, reg, #lo at words i, i+1: the address, else None."""
            a, b = words[i], words[i + 1]
            if a & 0x9F00001F != 0x90000000 | reg or b & 0xFFC003FF != 0x91000000 | reg << 5 | reg:
                return None
            pc = start + 4 * i
            imm = ((a >> 29) & 3) | (((a >> 5) & 0x7FFFF) << 2)
            if imm & (1 << 20):
                imm -= 1 << 21
            return (pc & ~0xFFF) + (imm << 12) + ((b >> 10) & 0xFFF)

        for i in range(2, len(words) - 12):
            allocator = bl_target(i)
            if allocator not in (new_fast, new_array):
                continue
            mt = address_into(i - 2, 0)
            if mt is None or mt in r.types:
                continue
            empty, field_offset = 0, None
            for j in range(i + 1, i + 12):
                w = words[j]
                if bl_target(j) not in (None, assign):
                    break
                if w == 0xF900040E and j >= 2:  # str x14, [x0, #8]
                    empty = address_into(j - 2, 14) or 0
                elif w & 0xFFC003FF == 0x9100026E:  # add x14, x19, #imm
                    if bl_target(j + 2) == assign or bl_target(j + 1) == assign:
                        field_offset = (w >> 10) & 0xFFF
                    break
            if field_offset is None:
                continue
            k = bisect.bisect_right(starts, start + 4 * i) - 1
            if k < 0:
                continue
            type_name = instance_fields.get((methods[k][1], field_offset))
            # RhpNewFast makes a generic instantiation; RhpNewArray an array (System.Int32[], int[] that no TypeMap
            # lists), its length in x1.
            if not type_name or (allocator == new_fast and "<" not in type_name) or \
                    (allocator == new_array and not type_name.endswith("[]")):
                continue
            if type_name in found and found[type_name][0] != mt:
                clashes.add(type_name)
            found.setdefault(type_name, (mt, empty))
    return {t: v for t, v in found.items() if t not in clashes}


def class_constructors(r, methods, nongc_fields, gc_cells):
    """{type: non-GC statics base} for each class whose static constructor the game's code checks for before using its
    statics: `adrp x0; add x0 = base; sub x0, x0, #8; ldar x0, [x0]; cbnz x0, <run it>` (the context 8 before the
    base). The base belongs to the class whose non-GC static fields start at it; for a class with GC statics only, to
    the class whose GC statics cell the code loads next. Where neither tells, the check's own method's class, when
    every check of that base agrees."""
    aot = r.aot
    starts = [a for a, _ in methods]
    nongc_start = {}
    for type_name, address in nongc_fields:
        nongc_start[type_name] = min(address, nongc_start.get(type_name, address))
    by_base = {}
    for type_name, address in nongc_start.items():
        by_base.setdefault(address, set()).add(type_name)
    votes = {}
    strong = {}
    for section in (".text", "__managedcode"):
        if section not in aot.sections:
            continue
        start, _, size, _ = aot.sections[section]
        blob = aot.data[aot.offset(start):aot.offset(start) + size // 4 * 4]
        words = [w for (w,) in struct.iter_unpack("<I", blob)]

        def address_into(i, reg=None):
            a, b = words[i], words[i + 1]
            rd = a & 0x1F
            if reg is not None and rd != reg:
                return None
            if a & 0x9F000000 != 0x90000000 or b & 0xFFC003FF != 0x91000000 | rd << 5 | rd:
                return None
            pc = start + 4 * i
            imm = ((a >> 29) & 3) | (((a >> 5) & 0x7FFFF) << 2)
            if imm & (1 << 20):
                imm -= 1 << 21
            return (pc & ~0xFFF) + (imm << 12) + ((b >> 10) & 0xFFF)

        for i in range(len(words) - 24):
            if words[i + 2] != 0xD1002000 or words[i + 3] != 0xC8DFFC00 or words[i + 4] & 0xFF00001F != 0xB5000000:
                continue
            base = address_into(i, 0)
            if base is None:
                continue
            if base in by_base and len(by_base[base]) == 1:
                strong.setdefault(base, set()).add(next(iter(by_base[base])))
                continue
            for j in range(i + 5, i + 20):
                cell = address_into(j)
                if cell in gc_cells and len(gc_cells[cell]) == 1:
                    strong.setdefault(base, set()).add(next(iter(gc_cells[cell])))
                    break
            k = bisect.bisect_right(starts, start + 4 * i) - 1
            if k >= 0:
                votes.setdefault(base, set()).add(methods[k][1])
    found = {}
    for base in set(strong) | set(votes):
        names = strong.get(base) or votes.get(base)
        if len(names) == 1:
            found.setdefault(next(iter(names)), set()).add(base)
    return {t: next(iter(b)) for t, b in found.items() if len(b) == 1}


def constructed_instantiations(r, methods, instance_fields, helpers, constructors):
    """Generic instantiations as constructors put a new one in a field after constructing it (JobItemPool's
    List`1<JobItem>): the MethodTable into x0, RhpNewFast, the object moved into a callee-saved register, its
    constructor called, then a barriered store at an offset of `this` (x19) of that register, whose field's declared
    type names it. constructors: {code: parameter types}. {type: (MethodTable, the List`1(int capacity) constructor
    run on it, else 0)}; a type seen with two MethodTables is left out."""
    aot = r.aot
    starts = [a for a, _ in methods]
    new_fast, assign = helpers["RhpNewFast"], helpers["RhpAssignRef"]
    found, clashes = {}, set()
    for section in (".text", "__managedcode"):
        if section not in aot.sections:
            continue
        start, _, size, _ = aot.sections[section]
        blob = aot.data[aot.offset(start):aot.offset(start) + size // 4 * 4]
        words = [w for (w,) in struct.iter_unpack("<I", blob)]

        def bl_target(i):
            w = words[i]
            if w & 0xFC000000 != 0x94000000:
                return None
            imm = w & 0x3FFFFFF
            if imm & (1 << 25):
                imm -= 1 << 26
            return start + 4 * i + 4 * imm

        for i in range(2, len(words) - 16):
            if bl_target(i) != new_fast:
                continue
            a, b = words[i - 2], words[i - 1]
            if a & 0x9F00001F != 0x90000000 or b & 0xFFC003FF != 0x91000000:
                continue
            pc = start + 4 * (i - 2)
            page = ((a >> 29) & 3) | (((a >> 5) & 0x7FFFF) << 2)
            if page & (1 << 20):
                page -= 1 << 21
            mt = (pc & ~0xFFF) + (page << 12) + ((b >> 10) & 0xFFF)
            if mt in r.types:
                continue
            held, constructed, field_offset = {0}, None, None
            for j in range(i + 1, i + 16):
                w = words[j]
                target = bl_target(j)
                if w & 0xFFE0FFE0 == 0xAA0003E0:  # mov xd, xs
                    d, src = w & 31, (w >> 16) & 31
                    if src in held:
                        held.add(d)
                    else:
                        held.discard(d)
                elif target is not None:
                    if target not in constructors:
                        break
                    constructed = target
                    held = {k for k in held if k >= 19}
                elif w & 0xFFC003FF == 0x9100026E:  # add x14, x19, #imm
                    store = words[j + 1]
                    if store & 0xFFE0FFFF == 0xAA0003EF and (store >> 16) & 31 in held and \
                            bl_target(j + 2) == assign:  # mov x15, held; bl RhpAssignRef
                        field_offset = (w >> 10) & 0xFFF
                    break
            if constructed is None or field_offset is None:
                continue
            k = bisect.bisect_right(starts, start + 4 * i) - 1
            if k < 0:
                continue
            type_name = instance_fields.get((methods[k][1], field_offset))
            if not type_name or "<" not in type_name:
                continue
            if type_name in found and found[type_name][0] != mt:
                clashes.add(type_name)
            sized = type_name.startswith("System.Collections.Generic.List`1<") and \
                constructors[constructed] == "System.Int32"
            found.setdefault(type_name, (mt, constructed if sized else 0))
    return {t: v for t, v in found.items() if t not in clashes}


def passed_instantiations(r, signatures, helpers):
    """Generic instantiations as the game passes a new one to a method: the MethodTable into x0, RhpNewFast, the object
    moved into a callee-saved register (constructors and delegate initialisers run between), then moved into an
    argument register of a call whose parameter's declared type names it (Action`1<System.Int32>, given to
    ClientApplication.ConnectToGameServer). signatures: {code: (static, [parameter types])}."""
    aot = r.aot
    new_fast = helpers["RhpNewFast"]
    found, clashes = {}, set()
    for section in (".text", "__managedcode"):
        if section not in aot.sections:
            continue
        start, _, size, _ = aot.sections[section]
        blob = aot.data[aot.offset(start):aot.offset(start) + size // 4 * 4]
        words = [w for (w,) in struct.iter_unpack("<I", blob)]
        held = {}  # register -> (MethodTable, index where it was made)
        for i in range(2, len(words)):
            w = words[i]
            if w & 0xFC000000 == 0x94000000:  # bl
                imm = w & 0x3FFFFFF
                if imm & (1 << 25):
                    imm -= 1 << 26
                target = start + 4 * i + 4 * imm
                if target == new_fast:
                    a, b = words[i - 2], words[i - 1]
                    mt = None
                    if a & 0x9F00001F == 0x90000000 and b & 0xFFC003FF == 0x91000000:
                        pc = start + 4 * (i - 2)
                        page = ((a >> 29) & 3) | (((a >> 5) & 0x7FFFF) << 2)
                        if page & (1 << 20):
                            page -= 1 << 21
                        mt = (pc & ~0xFFF) + (page << 12) + ((b >> 10) & 0xFFF)
                    held = {k: v for k, v in held.items() if k >= 19}
                    if mt is not None and mt not in r.types:
                        held[0] = (mt, i)
                    continue
                if target in signatures:
                    static, params = signatures[target]
                    for p, type_name in enumerate(params):
                        reg = p + (0 if static else 1)
                        if reg in held and "<" in type_name and "!" not in type_name:
                            mt = held[reg][0]
                            if type_name in found and found[type_name] != mt:
                                clashes.add(type_name)
                            found.setdefault(type_name, mt)
                held = {k: v for k, v in held.items() if k >= 19}
            elif w & 0xFFE0FFE0 == 0xAA0003E0:  # mov xd, xs
                d, src = w & 31, (w >> 16) & 31
                if src in held:
                    held[d] = held[src]
                else:
                    held.pop(d, None)
            elif w & 0xFC000000 in (0x14000000,) or w & 0xFFFFFC1F == 0xD65F0000:  # b, ret: a new path
                held = {}
            held = {k: v for k, v in held.items() if i - v[1] < 40}
    return {t: mt for t, mt in found.items() if t not in clashes}


def pinvoke_helpers(aot, pinvoke_return):
    """The P/Invoke transition's parts, for the layer's Blocking (a thread leaving managed mode as a P/Invoke does, so
    the collector scans its stack from there): RhpPInvokeReturn, checked against the runtime's PInvoke.S
    (`ldr x9, [x0, #16]` (the frame's thread); `mov x10, #0`; `str x10, [x9, #72]` (no transition frame);
    `adrp x9`/`ldr w9` RhpTrapThreads; `cbnz w9`; `ret`; `b RhpWaitForGC2`), and the two it names. The frame is
    RhpPInvoke's: FP at 0, return address at 8, thread at 16, flags at 24 (PTFF_SAVE_SP, 0x400), SP at 32."""
    words = struct.unpack_from("<8I", aot.data, aot.offset(pinvoke_return))
    if words[0] != 0xF9400809 or words[1] != 0xD280000A or words[2] != 0xF900252A or (words[3] & 0x9F00001F) != 0x90000009 \
            or (words[4] & 0xFFC003FF) != 0xB9400129 or (words[5] & 0xFF00001F) != 0x35000009 or words[6] != 0xD65F03C0 \
            or (words[7] & 0xFC000000) != 0x14000000:
        raise SystemExit(f"RhpPInvokeReturn is not at {pinvoke_return:#x} in this build")
    adrp = words[3]
    imm = (((adrp >> 5) & 0x7FFFF) << 2) | ((adrp >> 29) & 3)
    if imm & (1 << 20):
        imm -= 1 << 21
    page = ((pinvoke_return + 12) & ~0xFFF) + (imm << 12)
    trap = page + ((words[4] >> 10) & 0xFFF) * 4
    branch = words[7] & 0x3FFFFFF
    if branch & (1 << 25):
        branch -= 1 << 26
    wait = pinvoke_return + 28 + branch * 4
    return {"PInvokeReturn": pinvoke_return, "TrapThreads": trap, "WaitForGC2": wait}


def main(library, out):
    r = Resolver(library)
    aot, md = r.aot, r.md
    lines = []
    _, byte_array = new_array(Code(aot, r.names, r.starts))
    for mt, name in sorted(r.types.items()):
        lines.append(f"T\t{mt:x}\t{name}")
    lines.append(f"T\t{byte_array:x}\tSystem.Byte[]")

    # Methods: the InvokeMap named by owning MethodTable, then the stack trace map (framework code).
    seen = set()
    for m, _, o, address in invoke_map(aot):
        declaring = r.types.get(external(aot, o))
        if not declaring:
            continue
        try:
            static, returns, params = signature(md, m)
        except Exception:
            continue
        key = (address, declaring, md.method(m)["name"])
        if key in seen:
            continue
        seen.add(key)
        lines.append(f"M\t{address:x}\t{int(static)}\t{declaring}\t{md.method(m)['name']}\t{','.join(params)}\t{returns}")
    for type_handle, name, sig, address in method_addresses(aot, md):
        declaring = owner_name(md, type_handle)
        if not declaring:
            continue
        try:
            rd, at = md.r, sig
            convention, at = rd.unsigned(at)
            _, at = rd.unsigned(at)
            returns, at = rd.unsigned(at)
            returns = _type_name(md, returns)
        except Exception:
            convention, returns = 0, "?"
        static = 0 if convention & 0x20 else 1
        key = (address, declaring, md.text(name))
        if key in seen:
            continue
        seen.add(key)
        lines.append(f"M\t{address:x}\t{static}\t{declaring}\t{md.text(name)}\t{','.join(signature_params(md, sig))}\t{returns}")
    # Every declared method, compiled or not.
    declared = set()
    for _, full, handle in md.all_types():
        try:
            methods = md.type(handle)["methods"]
        except Exception:
            continue
        for m in methods:
            try:
                _, _, params = signature(md, offset(m))
                key = (full, md.method(offset(m))["name"], ",".join(params))
            except Exception:
                continue
            if key not in declared:
                declared.add(key)
                lines.append(f"D\t{key[0]}\t{key[1]}\t{key[2]}")
    # Constructors the maps leave out, as the game's own code calls them right after allocating.
    for owner, member, type_name in [("client_lib.ClientApplication", ".ctor(", "Logic.LogicDataTables")]:
        address = constructor_after_new(r, owner, member, r.mt[type_name])
        lines.append(f"M\t{address:x}\t0\t{type_name}\t.ctor\t\tSystem.Void")

    # Fields, by owning MethodTable; a generic type's canonical form is in no TypeMap, so its fields go by the
    # metadata's owner (records of generic types' fields are rarely shared). Instance fields carry their type.
    owner = {}
    for _, full, h in md.all_types():
        for f in md.type(h)["fields"]:
            owner.setdefault(offset(f), full)
    for f, flags, o, value in field_map(aot):
        declaring = r.types.get(external(aot, o))
        if not declaring and "`" in owner.get(f, ""):
            declaring = owner[f]
        if not declaring:
            continue
        name = md.field(f)["name"]
        if flags & 3 == 0:
            lines.append(f"F\t{declaring}\t{name}\tinstance\t{value}\t{field_type(md, f)}")
        else:
            if isinstance(value, int):
                continue  # a generic type's static: its storage is per instantiation
            if value[0] == "nongc-static":
                # The field's own address (its offset is in the reference): written as an address, offset 0.
                lines.append(f"F\t{declaring}\t{name}\tnongc-static\t{external(aot, value[1]):x}\t0\t{field_type(md, f)}")
            else:
                kind, cookie, field_offset = value
                lines.append(f"F\t{declaring}\t{name}\t{kind}\t{external(aot, cookie):x}\t{field_offset}\t{field_type(md, f)}")

    # Int constants (literal fields are in no map: their values are in the metadata).
    for _, full, h in md.all_types():
        for f in md.type(h)["fields"]:
            rd, at = md.r, offset(f)
            _, at = rd.unsigned(at)
            name, at = rd.unsigned(at)
            _, at = rd.unsigned(at)
            default, at = rd.unsigned(at)
            if not default:
                continue
            kind, where = untyped(default)
            if kind == CONSTANT_INT32:
                lines.append(f"C\t{full}\t{md.text(name)}\t{signed(rd, where)}")

    helpers = find_all(aot, r.names, r.starts, r.types, lambda at: pinvoke_helpers(aot, at))
    for name, address in helpers.items():
        lines.append(f"H\t{name}\t{address:x}")

    methods = sorted({(int(line.split("\t")[1], 16), line.split("\t")[3]) for line in lines if line[0] == "M"})
    instance_fields = {}
    for line in lines:
        cells = line.split("\t")
        if cells[0] == "F" and cells[3] == "instance":
            instance_fields[(cells[1], int(cells[4]))] = cells[5]
    stored = instantiations(r, methods, instance_fields, helpers)
    nongc_fields, gc_cells = [], {}
    for line in lines:
        cells = line.split("\t")
        if cells[0] == "F" and cells[3] == "nongc-static":
            nongc_fields.append((cells[1], int(cells[4], 16)))
        elif cells[0] == "F" and cells[3] == "gc-static":
            gc_cells.setdefault(int(cells[4], 16), set()).add(cells[1])
    for type_name, base in sorted(class_constructors(r, methods, nongc_fields, gc_cells).items()):
        lines.append(f"S\t{type_name}\t{base:x}")
    signatures = {}
    for line in lines:
        cells = line.split("\t")
        if cells[0] == "M":
            signatures.setdefault(int(cells[1], 16), (cells[2] == "1", parameter_list(cells[5])))
    for type_name, mt in passed_instantiations(r, signatures, helpers).items():
        stored.setdefault(type_name, (mt, 0))
    constructors = {}
    for line in lines:
        cells = line.split("\t")
        if cells[0] == "M" and cells[4] == ".ctor":
            constructors.setdefault(int(cells[1], 16), cells[5])
    sized = {}
    for type_name, (mt, constructor) in constructed_instantiations(r, methods, instance_fields, helpers,
                                                                   constructors).items():
        if type_name not in stored:
            stored[type_name] = (mt, 0)
            if constructor:
                sized[type_name] = constructor
    for type_name, (mt, empty) in sorted(stored.items()):
        lines.append(f"G\t{type_name}\t{mt:x}\t{empty:x}" + (f"\t{sized[type_name]:x}" if type_name in sized else ""))
    os.makedirs(os.path.dirname(os.path.abspath(out)), exist_ok=True)
    with open(out, "w") as file:
        file.write("# hades NativeAOT name index, " + os.path.basename(library) + "\n")
        file.write("\n".join(lines) + "\n")
    counts = {}
    for line in lines:
        counts[line[0]] = counts.get(line[0], 0) + 1
    print(out, counts)


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
