"""Finds the NativeAOT runtime's helpers and the framework layouts the index lists (its H lines), each by what it does
in the library's own code, so the tool holds no address of any build and refuses a build where a finder fails:

  RhpNewFast, RhNewString      the most called targets right after loading a class's, or the string's, MethodTable
  RhpAssignRef                 the most called target with x14 (the field) and x15 (the value) just set
  RhpNewArray, ByteArrayType   Compression.Decompress's allocation of its 4096-byte buffer
  ReversePInvokeEnter/Return   what the exported JNI_OnLoad calls first, and the call whose code restores the frame
  TlsGetAddr, ThreadTlsIndex   the call ReversePInvokeEnter makes for its thread, and the index it passes
  RhpPInvokeReturn             the call in JNI_OnLoad whose code is the runtime's PInvoke.S (index.pinvoke_helpers)
  RhHandleAlloc, RhHandleFree  the first calls of GCHandle's constructor and of WeakReference.Finalize
  EnsureClassConstructor       ClassConstructorRunner.CheckStaticClassConstructionReturnNonGCStaticBase, by name
  JNI_OnLoad                   the exported symbol
  Encoding*                    the default encoding LogicCarrierAIHandler.LoadFromFB hands its BinaryReader
  SortedList*, IntHashSet*     the fields SortedList`2.GetValueAtIndex and HashSet`1<int>.CopyTo read
  BinaryWriter*                the fields TcpConnection.GetSendStream's inlined BinaryWriter constructor writes
Local tooling only.
"""
import bisect
import collections
import struct


class NotFound(SystemExit):
    pass


def _branch(w, pc):
    """The target of a b or bl at pc, or None."""
    if w & 0x7C000000 != 0x14000000:
        return None
    imm = w & 0x3FFFFFF
    if imm & 0x2000000:
        imm -= 1 << 26
    return pc + imm * 4


def _adrp(w, pc):
    """(register, page) of an adrp at pc, or None."""
    if w & 0x9F000000 != 0x90000000:
        return None
    imm = ((w >> 29) & 3) | (((w >> 5) & 0x7FFFF) << 2)
    if imm & (1 << 20):
        imm -= 1 << 21
    return w & 31, (pc & ~0xFFF) + (imm << 12)


def _add_imm(w):
    """(rd, rn, imm) of add (immediate, 64-bit), or None."""
    if w & 0xFF800000 != 0x91000000:
        return None
    imm = (w >> 10) & 0xFFF
    if w & (1 << 22):
        imm <<= 12
    return w & 31, (w >> 5) & 31, imm


def _ldr(w):
    """(size, rt, rn, offset) of ldr (unsigned offset) of a w or x register, or None."""
    if w & 0xFFC00000 == 0xF9400000:
        return 8, w & 31, (w >> 5) & 31, ((w >> 10) & 0xFFF) * 8
    if w & 0xFFC00000 == 0xB9400000:
        return 4, w & 31, (w >> 5) & 31, ((w >> 10) & 0xFFF) * 4
    return None


def _strb(w):
    """(rt, rn, offset) of strb (unsigned offset), or None."""
    if w & 0xFFC00000 != 0x39000000:
        return None
    return w & 31, (w >> 5) & 31, (w >> 10) & 0xFFF


class Code:
    """The library's code as words, by virtual address."""

    def __init__(self, aot, names, starts):
        self.aot, self.names, self.starts = aot, names, starts
        self.by_name = collections.defaultdict(list)
        for address, name in names.items():
            self.by_name[name].append(address)

    def words(self, start, count):
        return struct.unpack_from(f"<{count}I", self.aot.data, self.aot.offset(start))

    def function(self, start):
        """[(pc, word)] of the function starting at start, to the next function start."""
        i = bisect.bisect_right(self.starts, start)
        end = self.starts[i] if i < len(self.starts) else start + 0x400
        return list(zip(range(start, end, 4), self.words(start, (end - start) // 4)))

    def method(self, prefix, check=None):
        """The address of the method named `prefix...` ("Type.Method(params)"); with `check`, the first copy it takes."""
        found = sorted(a for n, addrs in self.by_name.items() if n.startswith(prefix) for a in addrs)
        if check:
            found = [a for a in found if check(self.function(a))]
        if not found:
            raise NotFound(f"no method {prefix} in this build")
        return found[0]

    def calls(self, start):
        """The targets of the function's bl instructions, in order."""
        return [t for pc, w in self.function(start) if w >> 26 == 0b100101 for t in [_branch(w, pc)]]


def managed_code_votes(aot, types, string_mt):
    """RhpNewFast, RhNewString and RhpAssignRef, by the call sites over the managed code."""
    addr, off, size, _ = aot.sections["__managedcode"]
    words = struct.unpack_from(f"<{size // 4}I", aot.data, off)
    new, new_string, barrier = collections.Counter(), collections.Counter(), collections.Counter()
    page, at = None, -2
    for i, w in enumerate(words):
        pc = addr + 4 * i
        found = _adrp(w, pc)
        if found and found[0] == 0:
            page, at = found[1], i
            continue
        add = _add_imm(w)
        if add and add[:2] == (0, 0) and at == i - 1 and i + 1 < len(words):
            target = _branch(words[i + 1], pc + 4) if words[i + 1] >> 26 == 0b100101 else None
            if target is not None:
                value = page + add[2]
                if value == string_mt:
                    new_string[target] += 1
                elif value in types:
                    new[target] += 1
        if w >> 26 == 0b100101 and i >= 2 and {words[i - 1] & 31, words[i - 2] & 31} == {14, 15}:
            barrier[_branch(w, pc)] += 1
    return _winner(new, "RhpNewFast"), _winner(new_string, "RhNewString"), _winner(barrier, "RhpAssignRef")


def _winner(votes, what):
    ranked = votes.most_common(2)
    if not ranked or (len(ranked) > 1 and ranked[0][1] < 5 * ranked[1][1]):
        raise NotFound(f"{what}: no call site stands out ({ranked})")
    return ranked[0][0]


def new_array(code):
    """(RhpNewArray, byte[]'s MethodTable): Compression.Decompress allocates its buffer with x0 the MethodTable, x1
    4096 (mov x1, #0x1000), then the call."""
    body = code.function(code.method("Logic.Compression.Decompress("))
    for i in range(len(body) - 3):
        (pc, a), (_, b), (_, c), (_, d) = body[i:i + 4]
        page = _adrp(a, pc)
        add = _add_imm(b)
        if page and page[0] == 0 and add and add[:2] == (0, 0) and c in (0xD2820001, 0x52820001) and d >> 26 == 0b100101:
            return _branch(d, pc + 12), page[1] + add[2]
    raise NotFound("Compression.Decompress allocates no 4096-byte array in this build")


def exported(aot, name):
    """The address of an exported symbol (.dynsym)."""
    sym_addr, sym_off, sym_size, _ = aot.sections[".dynsym"]
    _, str_off, _, _ = aot.sections[".dynstr"]
    for at in range(sym_off, sym_off + sym_size, 24):
        name_at, info, _, _, value, _ = struct.unpack_from("<IBBHQQ", aot.data, at)
        end = aot.data.index(b"\0", str_off + name_at)
        if aot.data[str_off + name_at:end].decode() == name and value:
            return value
    raise NotFound(f"the library exports no {name}")


def reverse_pinvoke(code, jni_onload):
    """(Enter, Return, TlsGetAddr, ThreadTlsIndex). Enter is JNI_OnLoad's first call: it passes the thread's TLS index
    in x0 (adrp/add) to its first call, then saves and clears the thread's transition frame at an offset; Return is
    the call of JNI_OnLoad whose code is `ldp x9, x8, [x0]; str x9, [x8, #that offset]; ret`."""
    calls = code.calls(jni_onload)
    if not calls:
        raise NotFound("JNI_OnLoad makes no call")
    enter = calls[0]
    body = code.function(enter)
    tls_index = tls_get = frame = None
    for i in range(len(body) - 2):
        (pc, a), (_, b), (_, c) = body[i:i + 3]
        page, add = _adrp(a, pc), _add_imm(b)
        if page and page[0] == 0 and add and add[:2] == (0, 0) and c >> 26 == 0b100101:
            tls_index, tls_get = page[1] + add[2], _branch(c, pc + 8)
            for _, w in body[i + 3:]:
                load = _ldr(w)
                if load and load[0] == 8 and load[2] == 0:
                    frame = load[3]
                    break
            break
    if tls_index is None or frame is None:
        raise NotFound("ReversePInvokeEnter is not the shape expected in this build")
    restore = (0xA9402009, 0xF9000109 | (frame // 8) << 10, 0xD65F03C0)
    for target in calls[1:]:
        if code.words(target, 3) == restore:
            return enter, target, tls_get, tls_index
    raise NotFound("JNI_OnLoad calls no ReversePInvokeReturn in this build")


def pinvoke_return(code, jni_onload, check):
    """The call of JNI_OnLoad that `check` (index.pinvoke_helpers) takes as RhpPInvokeReturn."""
    for target in code.calls(jni_onload):
        try:
            return target, check(target)
        except SystemExit:
            continue
    raise NotFound("JNI_OnLoad calls no RhpPInvokeReturn in this build")


def first_call(code, prefix):
    calls = code.calls(code.method(prefix))
    if not calls or calls[0] in code.names:
        raise NotFound(f"{prefix} does not call into the runtime first in this build")
    return calls[0]


def default_encoding(code):
    """(non-GC statics base, GC statics cell, offset of the encoding there) as LogicCarrierAIHandler.LoadFromFB loads
    the encoding for its BinaryReader: adrp/add x0 (the class's non-GC base), sub x0, x0, #8 (its class constructor
    check), then adrp/ldr x2 (the cell) and ldr x2, [x2, #offset] just before the reader's constructor."""
    body = code.function(code.method("Logic.LogicCarrierAIHandler.LoadFromFB("))
    for i, (pc, w) in enumerate(body):
        if w >> 26 != 0b100101 or not code.names.get(_branch(w, pc), "").startswith("System.IO.BinaryReader..ctor("):
            continue
        base = cell = field = None
        for j in range(i - 1, max(i - 16, 1), -1):
            (pa, a), (_, b) = body[j - 1], body[j]
            page, load, add = _adrp(a, pa), _ldr(b), _add_imm(b)
            if cell is None and page and page[0] == 2 and load and load[0] == 8 and load[1:3] == (2, 2):
                cell = page[1] + load[3]
                nxt = _ldr(body[j + 1][1])
                field = nxt[3] if nxt and nxt[1:3] == (2, 2) else None
            if base is None and page and page[0] == 0 and add and add[:2] == (0, 0) and body[j + 1][1] == 0xD1002000:
                base = page[1] + add[2]
        if base and cell and field is not None:
            return base, cell, field
    raise NotFound("LogicCarrierAIHandler.LoadFromFB loads no default encoding the way expected in this build")


def sorted_list_fields(code):
    """(values array, size) as SortedList`2.GetValueAtIndex reads them: ldr w (size), then ldr x (values), off x0."""
    body = code.function(code.method("System.Collections.Generic.SortedList`2.GetValueAtIndex("))
    size = values = None
    for _, w in body:
        load = _ldr(w)
        if load and load[2] == 0:
            if load[0] == 4 and size is None:
                size = load[3]
            elif load[0] == 8 and values is None:
                values = load[3]
        if size is not None and values is not None:
            return values, size
    raise NotFound("SortedList`2.GetValueAtIndex reads no size and values the way expected in this build")


def int_hash_set_fields(code):
    """(entries, count) as HashSet`1<int>.CopyTo(T[], int, int) reads them: the copy whose entries are 12 bytes."""
    def twelve(body):  # mov wN, #12
        return any(w & 0xFFFFFFE0 == 0x52800180 for _, w in body)

    body = code.function(code.method("System.Collections.Generic.HashSet`1.CopyTo(", twelve))
    entries = count = None
    for _, w in body:
        load = _ldr(w)
        if load and load[2] == 0:
            if load[0] == 8 and entries is None:
                entries = load[3]
            elif load[0] == 4 and count is None:
                count = load[3]
        if entries is not None and count is not None:
            return entries, count
    raise NotFound("HashSet`1<int>.CopyTo reads no entries and count the way expected in this build")


def binary_writer_fields(code, types, new_fast):
    """(OutStream, _encoding, _useFastUtf8) as TcpConnection.GetSendStream's inlined BinaryWriter(Stream) writes them:
    the object from RhpNewFast with BinaryWriter's MethodTable, its first two fields through the write barrier (add
    x14), _leaveOpen cleared (strb wzr), then _useFastUtf8 (the next strb)."""
    writer_mt = next((mt for mt, name in types.items() if name == "System.IO.BinaryWriter"), None)
    body = code.function(code.method("Logic.TcpConnection.GetSendStream("))
    for i in range(len(body) - 3):
        (pc, a), (_, b), (pc_call, c), (_, d) = body[i:i + 4]
        page, add = _adrp(a, pc), _add_imm(b)
        if not (page and page[0] == 0 and add and page[1] + add[2] == writer_mt and _branch(c, pc_call) == new_fast):
            continue
        if d & 0xFFFFFFE0 != 0xAA0003E0:  # mov xW, x0
            break
        held = d & 31
        fields, cleared = [], None
        for _, w in body[i + 4:]:
            add = _add_imm(w)
            if add and add[0] == 14 and add[1] == held and len(fields) < 2:
                fields.append(add[2])
            store = _strb(w)
            if store and store[1] == held:
                if store[0] == 31 and cleared is None:
                    cleared = store[2]
                elif cleared is not None and store[2] != cleared:
                    return fields[0], fields[1], store[2]
        break
    raise NotFound("TcpConnection.GetSendStream builds no BinaryWriter the way expected in this build")


def allocators(aot, names, starts, types):
    """{address: name} of the allocators and the write barrier, for naming call targets (dis.py)."""
    string_mt = next((mt for mt, name in types.items() if name == "System.String"), None)
    new_fast, _, assign = managed_code_votes(aot, types, string_mt)
    array, _ = new_array(Code(aot, names, starts))
    return {new_fast: "RhpNewFast", array: "RhpNewArray", assign: "RhpAssignRef"}


def find_all(aot, names, starts, types, pinvoke_check):
    """The index's H lines: {name: address or offset}, each found as the module's docstring says."""
    code = Code(aot, names, starts)
    string_mt = next((mt for mt, name in types.items() if name == "System.String"), None)
    new_fast, new_string, assign = managed_code_votes(aot, types, string_mt)
    array, byte_array = new_array(code)
    jni_onload = exported(aot, "JNI_OnLoad")
    enter, leave, tls_get, tls_index = reverse_pinvoke(code, jni_onload)
    encoding_base, encoding_cell, encoding_offset = default_encoding(code)
    values, size = sorted_list_fields(code)
    entries, count = int_hash_set_fields(code)
    stream, encoding, fast_utf8 = binary_writer_fields(code, types, new_fast)
    found = {
        "RhpNewFast": new_fast, "RhpNewArray": array, "RhpAssignRef": assign, "RhNewString": new_string,
        "ReversePInvokeEnter": enter, "ReversePInvokeReturn": leave,
        "EnsureClassConstructor": code.method(
            "System.Runtime.CompilerServices.ClassConstructorRunner.CheckStaticClassConstructionReturnNonGCStaticBase("),
        "JNI_OnLoad": jni_onload,
        "RhHandleAlloc": first_call(code, "System.Runtime.InteropServices.GCHandle..ctor(System.Object"),
        "RhHandleFree": first_call(code, "System.WeakReference.Finalize("),
        "ByteArrayType": byte_array,
        "SortedListValuesField": values, "SortedListSizeField": size,
        "IntHashSetEntriesField": entries, "IntHashSetCountField": count,
        "TlsGetAddr": tls_get, "ThreadTlsIndex": tls_index,
        "EncodingNonGcBase": encoding_base, "EncodingGcCell": encoding_cell, "EncodingOffset": encoding_offset,
        "BinaryWriterStreamField": stream, "BinaryWriterEncodingField": encoding, "BinaryWriterFastUtf8Field": fast_utf8,
    }
    _, parts = pinvoke_return(code, jni_onload, pinvoke_check)
    found.update(parts)
    return found
