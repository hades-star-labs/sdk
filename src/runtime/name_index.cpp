// The name index, made from the game's library at start: every type's MethodTable, every method with a known code
// address, every field's offset or static cell, every int constant, the runtime's helpers and the framework layouts,
// each found by name or by what it does in the library's own code. Nothing here holds an address of any build, and a
// build where a finder finds nothing stops the start with what was not found, rather than making a wrong index.
//
// Lines, tab-separated, addresses as virtual addresses in the library (hex):
//   T  <MethodTable>  <type>
//   M  <code>  <static 0/1>  <type>  <name>  <parameter types, comma-joined>  <return type>
//   F  <type>  <name>  instance  <offset from the object's start>  <field type>
//   F  <type>  <name>  <gc-static|thread-static>  <base pointer cell>  <offset>  <field type>
//   F  <type>  <name>  nongc-static  <the field's own address>  0  <field type>
//   C  <type>  <name>  <int value>
//   G  <generic instantiation or array type>  <MethodTable>  <its empty _items array, for a List`1, else 0>
//      [<the List`1(int capacity) constructor the game runs on a new one, where no empty array is known>]
//   H  <helper>  <address>
//   S  <type>  <its non-GC statics base>   for a class whose static constructor the game checks for
//   D  <type>  <name>  <parameter types, comma-joined>   a method the metadata declares, compiled or not
//
// The metadata is read as .NET's own reader reads it, as NativeFormatReaderGen.cs in the .NET runtime (dotnet/runtime,
// MIT licence, (c) .NET Foundation and contributors) defines it.
#include "game_internal.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <vector>

namespace hslabs::unstable::game {

namespace {

using u64 = uint64_t;
using i64 = int64_t;

// A finder that does not find what it looks for in this build: the index is refused, never written wrong.
struct NotFound : std::runtime_error {
    using std::runtime_error::runtime_error;
};

// A read past the data, or a record that is not what it should be.
struct Malformed : std::runtime_error {
    using std::runtime_error::runtime_error;
};

std::string Hex(u64 value) {
    char text[24];
    std::snprintf(text, sizeof text, "%llx", static_cast<unsigned long long>(value));
    return text;
}

std::string Join(const std::vector<std::string> &parts, const std::string &between) {
    std::string out;
    for (size_t i = 0; i < parts.size(); i++) out += (i ? between : "") + parts[i];
    return out;
}

std::vector<std::string> SplitTabs(const std::string &line) {
    std::vector<std::string> cells;
    size_t at = 0;
    for (;;) {
        size_t tab = line.find('\t', at);
        cells.push_back(line.substr(at, tab == std::string::npos ? std::string::npos : tab - at));
        if (tab == std::string::npos) return cells;
        at = tab + 1;
    }
}

bool StartsWith(const std::string &text, const std::string &prefix) {
    return text.compare(0, prefix.size(), prefix) == 0;
}

// A map that remembers the order keys first came in: the finders go through what they find in the order found.
template <class K, class V>
struct Ordered {
    std::vector<K> keys;
    std::map<K, V> values;
    void Set(const K &key, const V &value) {
        if (values.find(key) == values.end()) keys.push_back(key);
        values[key] = value;
    }
    void SetDefault(const K &key, const V &value) {
        if (values.find(key) == values.end()) {
            keys.push_back(key);
            values.emplace(key, value);
        }
    }
    const V *Get(const K &key) const {
        auto found = values.find(key);
        return found == values.end() ? nullptr : &found->second;
    }
    bool Has(const K &key) const { return values.find(key) != values.end(); }
};

int32_t SignExtend(u64 value, int bits) {
    return static_cast<int32_t>(value & (u64(1) << (bits - 1)) ? static_cast<i64>(value) - (i64(1) << bits) : value);
}

// ---- The ELF file and NativeAOT's module header -------------------------------------------------------------------

constexpr uint32_t RelocationRelative = 1027;

struct Section {
    u64 addr, off, size;
    uint32_t kind;
};

struct RtrSection {
    u64 start;
    uint32_t length;
    uint16_t flags;
};

class AotFile {
public:
    explicit AotFile(const std::string &path) {
        std::ifstream file(path, std::ios::binary);
        if (!file) throw LayerError("could not read " + path);
        data.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
        u64 shoff = Read<u64>(0x28);
        uint16_t shentsize = Read<uint16_t>(0x3A), shnum = Read<uint16_t>(0x3C), shstrndx = Read<uint16_t>(0x3E);
        struct Raw {
            uint32_t name, kind;
            u64 addr, off, size;
        };
        std::vector<Raw> raw;
        for (int i = 0; i < shnum; i++) {
            u64 at = shoff + u64(i) * shentsize;
            raw.push_back({Read<uint32_t>(at), Read<uint32_t>(at + 4), Read<u64>(at + 16), Read<u64>(at + 24),
                           Read<u64>(at + 32)});
        }
        u64 names = raw.at(shstrndx).off;
        for (const Raw &r : raw) {
            sections.Set(CString(names + r.name), Section{r.addr, r.off, r.size, r.kind});
        }
        const Section &rela = SectionNamed(".rela.dyn");
        for (u64 i = rela.off; i < rela.off + rela.size; i += 24) {
            u64 where = Read<u64>(i), info = Read<u64>(i + 8);
            i64 addend = Read<i64>(i + 16);
            if ((info & 0xFFFFFFFF) == RelocationRelative) relocated[where] = static_cast<u64>(addend);
        }
        FindHeader();
    }

    template <class T>
    T Read(u64 at) const {
        if (at + sizeof(T) > data.size() || at + sizeof(T) < at) throw Malformed("a read past the library's end");
        T value;
        std::memcpy(&value, data.data() + at, sizeof(T));
        return value;
    }

    std::string CString(u64 at) const {
        if (at >= data.size()) throw Malformed("a name past the library's end");
        const char *start = reinterpret_cast<const char *>(data.data() + at);
        const void *end = std::memchr(start, 0, data.size() - at);
        if (!end) throw Malformed("an unterminated name");
        return std::string(start, static_cast<const char *>(end));
    }

    bool HasSection(const std::string &name) const { return sections.Has(name); }
    const Section &SectionNamed(const std::string &name) const {
        const Section *found = sections.Get(name);
        if (!found) throw NotFound("the library has no section " + name);
        return *found;
    }

    std::optional<u64> Offset(u64 vaddr) const {
        for (const auto &key : sections.keys) {
            const Section &s = sections.values.at(key);
            if (s.addr && s.addr <= vaddr && vaddr < s.addr + s.size && s.kind != 8) return vaddr - s.addr + s.off;
        }
        return std::nullopt;
    }
    u64 OffsetOf(u64 vaddr) const {
        auto at = Offset(vaddr);
        if (!at) throw Malformed("an address outside the library's file: " + Hex(vaddr));
        return *at;
    }
    std::optional<u64> Vaddr(u64 offset) const {
        for (const auto &key : sections.keys) {
            const Section &s = sections.values.at(key);
            if (s.addr && s.off <= offset && offset < s.off + s.size && s.kind != 8) return offset - s.off + s.addr;
        }
        return std::nullopt;
    }

    u64 Pointer(u64 vaddr) const {
        auto found = relocated.find(vaddr);
        if (found != relocated.end()) return found->second;
        return Read<u64>(OffsetOf(vaddr));
    }

    const RtrSection &Rtr(uint16_t ident) const {
        auto found = header.find(ident);
        if (found == header.end()) throw NotFound("the module header has no section " + std::to_string(ident));
        return found->second;
    }

    // A section of the module header, as the file holds it (cut at the file's end), or empty when not in the file.
    std::optional<std::vector<uint8_t>> Blob(uint16_t ident) const {
        const RtrSection &s = Rtr(ident);
        auto at = Offset(s.start);
        if (!at) return std::nullopt;
        u64 end = std::min<u64>(*at + s.length, data.size());
        return std::vector<uint8_t>(data.begin() + std::min<u64>(*at, data.size()), data.begin() + end);
    }

    // The words of a code section, by its place in the file through its address, as the finders read them.
    std::vector<uint32_t> SectionWords(const Section &s) const {
        u64 at = OffsetOf(s.addr);
        std::vector<uint32_t> words(s.size / 4);
        if (at + words.size() * 4 > data.size()) throw Malformed("a code section past the library's end");
        std::memcpy(words.data(), data.data() + at, words.size() * 4);
        return words;
    }

    std::vector<uint8_t> data;
    Ordered<std::string, Section> sections;
    std::unordered_map<u64, u64> relocated;
    std::map<uint16_t, RtrSection> header;

private:
    void FindHeader() {
        static const char signature[] = {'R', 'T', 'R', 0};
        auto first = std::search(data.begin(), data.end(), signature, signature + 4);
        if (first == data.end() || std::search(first + 1, data.end(), signature, signature + 4) != data.end()) {
            throw NotFound("expected exactly one RTR header");
        }
        u64 at = static_cast<u64>(first - data.begin());
        uint16_t count = Read<uint16_t>(at + 12);
        uint8_t entrySize = Read<uint8_t>(at + 14);
        auto base = Vaddr(at);
        if (!base) throw Malformed("the RTR header is outside the library's sections");
        for (u64 k = 0; k < count; k++) {
            u64 row = *base + 16 + k * entrySize;
            u64 rowAt = OffsetOf(row);
            uint16_t ident = Read<uint16_t>(rowAt), flags = Read<uint16_t>(rowAt + 2);
            uint32_t length = Read<uint32_t>(rowAt + 4);
            header[ident] = RtrSection{Pointer(row + 8), length, flags};
        }
    }
};

// ---- NativeAOT's embedded reflection metadata ---------------------------------------------------------------------

constexpr uint32_t MetadataSignature = 0xDEADDFFD;

std::string HandleTypeName(u64 kind) {
    static const std::map<u64, const char *> names = {{0x1A, "ConstantStringValue"},
                                                      {0x23, "Field"},
                                                      {0x28, "Method"},
                                                      {0x2F, "NamespaceDefinition"},
                                                      {0x38, "ScopeDefinition"},
                                                      {0x3A, "TypeDefinition"},
                                                      {0x3D, "TypeReference"},
                                                      {0x3E, "TypeSpecification"},
                                                      {0x2B, "MethodSignature"},
                                                      {0x24, "FieldSignature"},
                                                      {0x30, "NamespaceReference"},
                                                      {0x36, "QualifiedMethod"},
                                                      {0x29, "MethodInstantiation"},
                                                      {0x3C, "TypeInstantiationSignature"},
                                                      {0x37, "SZArraySignature"},
                                                      {0x02, "ByReferenceSignature"},
                                                      {0x32, "PointerSignature"},
                                                      {0x3F, "TypeVariableSignature"},
                                                      {0x2C, "MethodTypeVariableSignature"},
                                                      {0x01, "ArraySignature"}};
    auto found = names.find(kind);
    if (found != names.end()) return found->second;
    char text[24];
    std::snprintf(text, sizeof text, "0x%llx", static_cast<unsigned long long>(kind));
    return text;
}

class Reader {
public:
    explicit Reader(const std::vector<uint8_t> &blob) : b(blob) {}

    uint8_t Byte(u64 at) const {
        if (at >= b.size()) throw Malformed("a read past the metadata's end");
        return b[at];
    }
    uint32_t Word(u64 at) const {
        uint32_t value = 0;
        for (int i = 0; i < 4; i++) value |= uint32_t(Byte(at + i)) << (8 * i);
        return value;
    }

    std::pair<u64, u64> Unsigned(u64 at) const {
        uint8_t b0 = Byte(at);
        if ((b0 & 1) == 0) return {b0 >> 1, at + 1};
        if ((b0 & 3) == 1) return {(b0 >> 2) | (u64(Byte(at + 1)) << 6), at + 2};
        if ((b0 & 7) == 3) return {(b0 >> 3) | (u64(Byte(at + 1)) << 5) | (u64(Byte(at + 2)) << 13), at + 3};
        if ((b0 & 15) == 7) {
            return {(b0 >> 4) | (u64(Byte(at + 1)) << 4) | (u64(Byte(at + 2)) << 12) | (u64(Byte(at + 3)) << 20),
                    at + 4};
        }
        if ((b0 & 31) == 15) return {Word(at + 1), at + 5};
        throw Malformed("bad unsigned at " + Hex(at));
    }

    std::pair<std::string, u64> String(u64 at) const {
        auto [n, after] = Unsigned(at);
        u64 start = std::min<u64>(after, b.size()), end = std::min<u64>(after + n, b.size());
        return {std::string(b.begin() + start, b.begin() + end), after + n};
    }

    std::pair<std::vector<u64>, u64> Handles(u64 at) const {
        auto [count, next] = Unsigned(at);
        std::vector<u64> items;
        for (u64 i = 0; i < count; i++) {
            auto [value, after] = Unsigned(next);
            items.push_back(value);
            next = after;
        }
        return {items, next};
    }

    u64 SkipBytes(u64 at) const {
        auto [count, after] = Unsigned(at);
        return after + count;
    }

    const std::vector<uint8_t> &b;
};

u64 HandleOffset(u64 handle) { return handle & 0x01FFFFFF; }

struct TypeRecord {
    u64 flags = 0;
    std::optional<std::string> name;
    std::vector<u64> nested, methods, fields;
};

struct MethodRecord {
    u64 flags = 0;
    std::optional<std::string> name;
    u64 signature = 0;
};

struct TypeEntry {
    std::string full;
    u64 handle;
};

class Metadata {
public:
    explicit Metadata(std::vector<uint8_t> blob) : bytes(std::move(blob)), r(bytes) {
        if (r.Word(0) != MetadataSignature) throw NotFound("no metadata signature");
        scopes = r.Handles(4).first;
    }

    std::optional<std::string> Text(u64 handle) const {
        if (!HandleOffset(handle)) return std::nullopt;
        return r.String(HandleOffset(handle)).first;
    }
    // A text joined to another (an error when there is none), or written out ("None" when there is none).
    std::string Joined(u64 handle) const {
        auto text = Text(handle);
        if (!text) throw Malformed("a name joined where there is none");
        return *text;
    }
    std::string Formatted(u64 handle) const { return Text(handle).value_or("None"); }

    TypeRecord Type(u64 handle) const {
        u64 at = HandleOffset(handle);
        TypeRecord t;
        std::tie(t.flags, at) = r.Unsigned(at);
        at = r.Unsigned(at).second;  // base
        at = r.Unsigned(at).second;  // namespace
        u64 name;
        std::tie(name, at) = r.Unsigned(at);
        at = r.Unsigned(at).second;  // size
        at = r.Unsigned(at).second;  // packing
        at = r.Unsigned(at).second;  // enclosing
        std::tie(t.nested, at) = r.Handles(at);
        std::tie(t.methods, at) = r.Handles(at);
        std::tie(t.fields, at) = r.Handles(at);
        t.name = Text(name);
        return t;
    }

    MethodRecord Method(u64 handle) const {
        u64 at = HandleOffset(handle);
        MethodRecord m;
        std::tie(m.flags, at) = r.Unsigned(at);
        at = r.Unsigned(at).second;  // impl
        u64 name;
        std::tie(name, at) = r.Unsigned(at);
        std::tie(m.signature, at) = r.Unsigned(at);
        m.name = Text(name);
        return m;
    }

    std::optional<std::string> FieldName(u64 handle) const {
        u64 at = HandleOffset(handle);
        at = r.Unsigned(at).second;  // flags
        return Text(r.Unsigned(at).first);
    }

    // Every type definition, nested ones as Outer+Inner.
    const std::vector<TypeEntry> &AllTypes() {
        if (!walked) {
            walked = true;
            for (u64 scope : scopes) {
                u64 at = HandleOffset(scope);
                at = r.Unsigned(at).second;  // flags
                at = r.Unsigned(at).second;  // name
                at = r.Unsigned(at).second;  // hash algorithm
                for (int i = 0; i < 4; i++) at = r.Unsigned(at).second;
                at = r.SkipBytes(at);
                at = r.Unsigned(at).second;  // culture
                WalkNamespace(r.Unsigned(at).first, "");
            }
        }
        return types;
    }

    std::vector<uint8_t> bytes;
    Reader r;
    std::vector<u64> scopes;

private:
    void WalkType(u64 handle, const std::string &prefix) {
        TypeRecord t = Type(handle);
        if (!t.name) throw Malformed("a type with no name");
        std::string full = prefix + *t.name;
        types.push_back({full, handle});
        for (u64 inner : t.nested) WalkType(inner, full + "+");
    }

    void WalkNamespace(u64 handle, const std::string &prefix) {
        u64 at = HandleOffset(handle);
        at = r.Unsigned(at).second;  // parent
        u64 name;
        std::tie(name, at) = r.Unsigned(at);
        std::vector<u64> typeHandles, children;
        std::tie(typeHandles, at) = r.Handles(at);
        at = r.Handles(at).second;  // forwarders
        std::tie(children, at) = r.Handles(at);
        auto text = Text(name);
        std::string here = prefix + (text && !text->empty() ? *text + "." : "");
        for (u64 t : typeHandles) WalkType(t, here);
        for (u64 child : children) WalkNamespace(child, here);
    }

    bool walked = false;
    std::vector<TypeEntry> types;
};

// (owning type handle, name, signature, code address) of every method in the stack trace map (StackTraceMetadata.cs
// PopulateRvaToTokenMap); hidden entries (StackTraceHidden, compiler stubs) are skipped.
struct StackTraceRow {
    uint32_t owner;
    std::optional<u64> name, signature;
    u64 address;
};

int32_t SignedCompressed(const std::vector<uint8_t> &b, u64 &at) {
    auto byte = [&](u64 i) -> u64 {
        if (i >= b.size()) throw Malformed("a read past a table's end");
        return b[i];
    };
    u64 b0 = byte(at);
    if ((b0 & 1) == 0) {
        at += 1;
        return SignExtend(b0 >> 1, 7);
    }
    if ((b0 & 3) == 1) {
        u64 v = (b0 >> 2) | (byte(at + 1) << 6);
        at += 2;
        return SignExtend(v, 14);
    }
    if ((b0 & 7) == 3) {
        u64 v = (b0 >> 3) | (byte(at + 1) << 5) | (byte(at + 2) << 13);
        at += 3;
        return SignExtend(v, 21);
    }
    if ((b0 & 15) == 7) {
        u64 v = (b0 >> 4) | (byte(at + 1) << 4) | (byte(at + 2) << 12) | (byte(at + 3) << 20);
        at += 4;
        return SignExtend(v, 28);
    }
    u64 v = byte(at + 1) | (byte(at + 2) << 8) | (byte(at + 3) << 16) | (byte(at + 4) << 24);
    at += 5;
    return static_cast<int32_t>(static_cast<uint32_t>(v));
}

std::vector<StackTraceRow> MethodAddresses(const AotFile &aot) {
    u64 start = aot.Rtr(327).start;
    auto blob = aot.Blob(327);
    if (!blob) throw Malformed("the stack trace map is not in the file");
    const std::vector<uint8_t> &b = *blob;
    Reader r(b);
    int32_t count = static_cast<int32_t>(r.Word(0));
    u64 at = 4;
    std::optional<uint32_t> owner;
    std::optional<u64> name, signature;
    std::vector<StackTraceRow> rows;
    for (int32_t i = 0; i < count; i++) {
        uint8_t command = r.Byte(at);
        at += 1;
        if (command & 0x01) {
            owner = r.Word(at);
            at += 4;
        }
        if (command & 0x02) std::tie(*(name = 0), at) = r.Unsigned(at);
        if (command & 0x04) std::tie(*(signature = 0), at) = r.Unsigned(at);
        if (command & 0x08) {
            std::tie(*(signature = 0), at) = r.Unsigned(at);
            at = r.Unsigned(at).second;
        }
        u64 target = start + at + static_cast<i64>(static_cast<int32_t>(r.Word(at)));
        at += 4;
        if (!(command & 0x10) && owner) rows.push_back({*owner, name, signature, target});
    }
    return rows;
}

// The offset of each entry's value tuple in a NativeHashtable at the blob's start (NativeFormatReader.cs).
std::vector<u64> HashtableEntries(const std::vector<uint8_t> &blob) {
    if (blob.empty()) throw Malformed("an empty table");
    uint8_t header = blob[0];
    u64 base = 1, buckets = u64(1) << (header >> 2), size = u64(1) << (header & 3);
    if (size == 8) throw Malformed("a table with 8-byte buckets");
    auto cell = [&](u64 i) -> u64 {
        u64 at = base + size * i, value = 0;
        for (u64 k = 0; k < size; k++) {
            if (at + k >= blob.size()) throw Malformed("a table past its end");
            value |= u64(blob[at + k]) << (8 * k);
        }
        return value;
    };
    std::vector<u64> table;
    for (u64 i = 0; i <= buckets; i++) table.push_back(cell(i));
    std::vector<u64> entries;
    for (u64 i = 0; i < buckets; i++) {
        u64 at = base + table[i], end = base + table[i + 1];
        while (at < end) {
            at += 1;
            u64 deltaAt = at;
            int32_t delta = SignedCompressed(blob, at);
            entries.push_back(deltaAt + delta);
        }
    }
    return entries;
}

// An external reference (CommonFixupsTable): a 4-byte pointer relative to its own place.
u64 External(const AotFile &aot, u64 index, uint16_t section = 308) {
    u64 where = aot.Rtr(section).start + 4 * index;
    return where + static_cast<i64>(aot.Read<int32_t>(aot.OffsetOf(where)));
}

struct InvokeEntry {
    u64 method, flags, owner, address;
};

std::vector<InvokeEntry> InvokeMap(const AotFile &aot) {
    auto blob = aot.Blob(306);
    if (!blob) throw Malformed("the invoke map is not in the file");
    Reader r(*blob);
    std::vector<InvokeEntry> out;
    for (u64 at : HashtableEntries(*blob)) {
        u64 flags, method, owner, entry;
        std::tie(flags, at) = r.Unsigned(at);
        std::tie(method, at) = r.Unsigned(at);
        std::tie(owner, at) = r.Unsigned(at);
        if (!(flags & 0x20)) continue;
        std::tie(entry, at) = r.Unsigned(at);
        out.push_back({method, flags, owner, External(aot, entry)});
    }
    return out;
}

// A FieldAccessMap entry: storage 'i' an offset (instance, or a generic type's static), 'n' non-GC static (cookie),
// 'g' GC static and 't' thread static (cookie and offset).
struct FieldMapEntry {
    u64 field, flags, owner;
    char storage;
    u64 value, cookie;
};

std::vector<FieldMapEntry> FieldMap(const AotFile &aot) {
    auto blob = aot.Blob(309);
    if (!blob) throw Malformed("the field map is not in the file");
    Reader r(*blob);
    std::vector<FieldMapEntry> out;
    for (u64 at : HashtableEntries(*blob)) {
        u64 flags, owner, field;
        std::tie(flags, at) = r.Unsigned(at);
        std::tie(owner, at) = r.Unsigned(at);
        std::tie(field, at) = r.Unsigned(at);
        u64 storage = flags & 3;
        FieldMapEntry e{field, flags, owner, 'i', 0, 0};
        if (storage == 0 || (flags & 0x20)) {
            e.value = r.Unsigned(at).first;
        } else if (storage == 1) {
            e.storage = 'n';
            e.cookie = r.Unsigned(at).first;
        } else {
            e.storage = storage == 2 ? 'g' : 't';
            std::tie(e.cookie, at) = r.Unsigned(at);
            e.value = r.Unsigned(at).first;
        }
        out.push_back(e);
    }
    return out;
}

std::pair<u64, u64> Untyped(u64 value) { return {value & 0x7F, value >> 7}; }

std::string NamespaceName(const Metadata &md, u64 value) {
    std::vector<std::string> parts;
    while (value && (Untyped(value).first == 0x2F || Untyped(value).first == 0x30)) {
        auto [parent, at] = md.r.Unsigned(Untyped(value).second);
        u64 name = md.r.Unsigned(at).first;
        auto text = md.Text(name);
        if (text && !text->empty()) parts.push_back(*text);
        value = parent;
    }
    std::reverse(parts.begin(), parts.end());
    return Join(parts, ".");
}

std::string DefinitionName(const Metadata &md, u64 at) {
    at = md.r.Unsigned(at).second;
    at = md.r.Unsigned(at).second;
    u64 ns, name;
    std::tie(ns, at) = md.r.Unsigned(at);
    std::tie(name, at) = md.r.Unsigned(at);
    std::string space = NamespaceName(md, (ns << 7) | 0x2F);
    return (space.empty() ? "" : space + ".") + md.Joined(name);
}

// An untyped type handle as C#-ish text.
std::string TypeName(const Metadata &md, u64 value, int depth = 0) {
    if (depth > 12 || !value) return "?";
    auto [k, at] = Untyped(value);
    const Reader &r = md.r;
    if (k == 0x3A) return DefinitionName(md, at);
    if (k == 0x3D) {
        u64 parent, name;
        std::tie(parent, at) = r.Unsigned(at);
        std::tie(name, at) = r.Unsigned(at);
        if (Untyped(parent).first == 0x3A || Untyped(parent).first == 0x3D) {
            return TypeName(md, parent, depth + 1) + "+" + md.Joined(name);
        }
        std::string space = NamespaceName(md, parent);
        return (space.empty() ? "" : space + ".") + md.Joined(name);
    }
    if (k == 0x3E) return TypeName(md, r.Unsigned(at).first, depth + 1);
    if (k == 0x37) return TypeName(md, r.Unsigned(at).first, depth + 1) + "[]";
    if (k == 0x01) return TypeName(md, r.Unsigned(at).first, depth + 1) + "[,]";
    if (k == 0x02) return TypeName(md, r.Unsigned(at).first, depth + 1) + "&";
    if (k == 0x32) return TypeName(md, r.Unsigned(at).first, depth + 1) + "*";
    if (k == 0x3C) {
        u64 generic;
        std::vector<u64> arguments;
        std::tie(generic, at) = r.Unsigned(at);
        std::tie(arguments, at) = r.Handles(at);
        std::vector<std::string> names;
        for (u64 a : arguments) names.push_back(TypeName(md, a, depth + 1));
        return TypeName(md, generic, depth + 1) + "<" + Join(names, ",") + ">";
    }
    if (k == 0x3F) return "!" + std::to_string(r.Unsigned(at).first);
    if (k == 0x2C) return "!!" + std::to_string(r.Unsigned(at).first);
    return HandleTypeName(k);
}

struct Signature {
    bool isStatic;
    std::string returns;
    std::vector<std::string> parameters;
};

// (static, return type, parameter types) of a method, from its MethodSignature.
Signature SignatureOf(const Metadata &md, u64 method) {
    MethodRecord m = md.Method(method);
    u64 at = m.signature, returns;
    at = md.r.Unsigned(at).second;
    at = md.r.Unsigned(at).second;
    std::tie(returns, at) = md.r.Unsigned(at);
    std::vector<u64> parameters = md.r.Handles(at).first;
    Signature s{(m.flags & 0x10) != 0, TypeName(md, returns), {}};
    for (u64 p : parameters) s.parameters.push_back(TypeName(md, p));
    return s;
}

// The stack trace map's owning type, a full 32-bit handle (type << 25 | offset); empty when it cannot be named.
std::optional<std::string> OwnerName(const Metadata &md, u64 handle) {
    try {
        return TypeName(md, ((handle & 0x01FFFFFF) << 7) | (handle >> 25));
    } catch (const std::exception &) {
        return std::nullopt;
    }
}

std::vector<std::string> SignatureParams(const Metadata &md, std::optional<u64> sig) {
    try {
        if (!sig) throw Malformed("no signature");
        u64 at = *sig;
        for (int i = 0; i < 3; i++) at = md.r.Unsigned(at).second;
        std::vector<std::string> out;
        for (u64 p : md.r.Handles(at).first) out.push_back(TypeName(md, p));
        return out;
    } catch (const std::exception &) {
        return {"?"};
    }
}

// {MethodTable: full type name} from the TypeMap, in the order the map gives them.
Ordered<u64, std::string> TypeMap(const AotFile &aot, Metadata &md) {
    std::unordered_map<u64, std::string> full;
    for (const TypeEntry &t : md.AllTypes()) full[HandleOffset(t.handle)] = t.full;
    auto blob = aot.Blob(301);
    if (!blob) throw Malformed("the type map is not in the file");
    Reader r(*blob);
    Ordered<u64, std::string> names;
    for (u64 at : HashtableEntries(*blob)) {
        u64 index, handle;
        std::tie(index, at) = r.Unsigned(at);
        std::tie(handle, at) = r.Unsigned(at);
        auto found = full.find(handle & 0x01FFFFFF);
        names.Set(External(aot, index), found == full.end() ? "?" : found->second);
    }
    return names;
}

// {code address: "Type.Method(params)"} from the InvokeMap (game code) and the stack trace map (framework).
std::unordered_map<u64, std::string> MethodNames(const AotFile &aot, Metadata &md,
                                                 const Ordered<u64, std::string> &types) {
    std::unordered_map<u64, std::string> owner;
    for (const TypeEntry &t : md.AllTypes()) {
        for (u64 m : md.Type(t.handle).methods) owner[HandleOffset(m)] = t.full;
    }
    std::unordered_map<u64, std::string> names;
    for (const InvokeEntry &e : InvokeMap(aot)) {
        std::vector<std::string> params;
        try {
            params = SignatureOf(md, e.method).parameters;
        } catch (const std::exception &) {
            params = {"?"};
        }
        const std::string *declaring = types.Get(External(aot, e.owner));
        std::string name;
        if (declaring) {
            name = *declaring;
        } else {
            auto found = owner.find(e.method);
            name = found == owner.end() ? "?" : found->second;
        }
        names.emplace(e.address,
                      name + "." + md.Method(e.method).name.value_or("None") + "(" + Join(params, ", ") + ")");
    }
    for (const StackTraceRow &row : MethodAddresses(aot)) {
        auto declaring = OwnerName(md, row.owner);
        if (!declaring || declaring->empty()) continue;
        if (!row.name) throw Malformed("a stack trace entry with no name");
        names.emplace(row.address, *declaring + "." + md.Formatted(*row.name) + "(" +
                                       Join(SignatureParams(md, row.signature), ", ") + ")");
    }
    return names;
}

// ---- Function starts ------------------------------------------------------------------------------------------------

std::vector<u64> FunctionStarts(const AotFile &aot) {
    const Section &hdr = aot.SectionNamed(".eh_frame_hdr");
    u64 at = aot.OffsetOf(hdr.addr);
    uint8_t version = aot.Read<uint8_t>(at), countEnc = aot.Read<uint8_t>(at + 2), tableEnc = aot.Read<uint8_t>(at + 3);
    if (version != 1 || countEnc != 0x03 || tableEnc != 0x3B) throw NotFound("unexpected .eh_frame_hdr encodings");
    uint32_t count = aot.Read<uint32_t>(at + 8);
    std::vector<u64> starts;
    for (uint32_t i = 0; i < count; i++)
        starts.push_back(hdr.addr + static_cast<i64>(aot.Read<int32_t>(at + 12 + 8 * i)));
    return starts;
}

// ---- The runtime's helpers, by what they do ------------------------------------------------------------------------

std::optional<u64> Branch(uint32_t w, u64 pc) {
    if ((w & 0x7C000000) != 0x14000000) return std::nullopt;
    i64 imm = w & 0x3FFFFFF;
    if (imm & 0x2000000) imm -= i64(1) << 26;
    return pc + imm * 4;
}

bool IsBl(uint32_t w) { return w >> 26 == 0b100101; }

std::optional<std::pair<int, u64>> Adrp(uint32_t w, u64 pc) {
    if ((w & 0x9F000000) != 0x90000000) return std::nullopt;
    i64 imm = ((w >> 29) & 3) | (((w >> 5) & 0x7FFFF) << 2);
    if (imm & (1 << 20)) imm -= i64(1) << 21;
    return std::make_pair(int(w & 31), (pc & ~u64(0xFFF)) + (imm << 12));
}

struct AddImm {
    int rd, rn;
    u64 imm;
};
std::optional<AddImm> AddImmediate(uint32_t w) {
    if ((w & 0xFF800000) != 0x91000000) return std::nullopt;
    u64 imm = (w >> 10) & 0xFFF;
    if (w & (1 << 22)) imm <<= 12;
    return AddImm{int(w & 31), int((w >> 5) & 31), imm};
}

struct Load {
    int size, rt, rn;
    u64 offset;
};
std::optional<Load> Ldr(uint32_t w) {
    if ((w & 0xFFC00000) == 0xF9400000) return Load{8, int(w & 31), int((w >> 5) & 31), ((w >> 10) & 0xFFF) * 8};
    if ((w & 0xFFC00000) == 0xB9400000) return Load{4, int(w & 31), int((w >> 5) & 31), ((w >> 10) & 0xFFF) * 4};
    return std::nullopt;
}

struct StoreByte {
    int rt, rn;
    u64 offset;
};
std::optional<StoreByte> Strb(uint32_t w) {
    if ((w & 0xFFC00000) != 0x39000000) return std::nullopt;
    return StoreByte{int(w & 31), int((w >> 5) & 31), (w >> 10) & 0xFFF};
}

using Body = std::vector<std::pair<u64, uint32_t>>;

// The library's code as words, by virtual address.
class Code {
public:
    Code(const AotFile &aot, const std::unordered_map<u64, std::string> &names, const std::vector<u64> &starts)
        : aot(aot), names(names), starts(starts) {}

    std::vector<uint32_t> Words(u64 start, u64 count) const {
        u64 at = aot.OffsetOf(start);
        std::vector<uint32_t> words(count);
        for (u64 i = 0; i < count; i++) words[i] = aot.Read<uint32_t>(at + 4 * i);
        return words;
    }

    Body Function(u64 start) const {
        auto next = std::upper_bound(starts.begin(), starts.end(), start);
        u64 end = next != starts.end() ? *next : start + 0x400;
        Body body;
        u64 count = end > start ? (end - start) / 4 : 0;
        std::vector<uint32_t> words = Words(start, count);
        for (u64 i = 0; i < count; i++) body.emplace_back(start + 4 * i, words[i]);
        return body;
    }

    u64 Method(const std::string &prefix, const std::function<bool(const Body &)> &check = {}) const {
        std::vector<u64> found;
        for (const auto &[address, name] : names) {
            if (StartsWith(name, prefix)) found.push_back(address);
        }
        std::sort(found.begin(), found.end());
        for (u64 address : found) {
            if (!check || check(Function(address))) return address;
        }
        throw NotFound("no method " + prefix + " in this build");
    }

    std::vector<u64> Calls(u64 start) const {
        std::vector<u64> targets;
        for (const auto &[pc, w] : Function(start)) {
            if (IsBl(w)) targets.push_back(*Branch(w, pc));
        }
        return targets;
    }

    std::string NameOf(u64 address) const {
        auto found = names.find(address);
        return found == names.end() ? "" : found->second;
    }
    bool Named(u64 address) const { return names.count(address) != 0; }

    const AotFile &aot;
    const std::unordered_map<u64, std::string> &names;
    const std::vector<u64> &starts;
};

u64 Winner(const std::map<u64, u64> &votes, const std::string &what) {
    std::vector<std::pair<u64, u64>> ranked;  // (count, target)
    for (const auto &[target, count] : votes) ranked.emplace_back(count, target);
    std::sort(ranked.begin(), ranked.end(), [](const auto &a, const auto &b) { return a.first > b.first; });
    if (ranked.empty() || (ranked.size() > 1 && ranked[0].first < 5 * ranked[1].first)) {
        throw NotFound(what + ": no call site stands out");
    }
    return ranked[0].second;
}

std::optional<u64> FirstTypeNamed(const Ordered<u64, std::string> &types, const std::string &name) {
    for (u64 mt : types.keys) {
        if (types.values.at(mt) == name) return mt;
    }
    return std::nullopt;
}

// RhpNewFast and RhNewString, the most called targets right after loading a class's, or the string's, MethodTable;
// RhpAssignRef, the most called target with x14 (the field) and x15 (the value) just set.
std::tuple<u64, u64, u64> ManagedCodeVotes(const AotFile &aot, const Ordered<u64, std::string> &types,
                                           std::optional<u64> stringMt) {
    const Section &code = aot.SectionNamed("__managedcode");
    std::vector<uint32_t> words(code.size / 4);
    for (u64 i = 0; i < words.size(); i++) words[i] = aot.Read<uint32_t>(code.off + 4 * i);
    std::map<u64, u64> created, createdStrings, barriers;
    u64 page = 0;
    i64 at = -2;
    for (u64 i = 0; i < words.size(); i++) {
        uint32_t w = words[i];
        u64 pc = code.addr + 4 * i;
        auto found = Adrp(w, pc);
        if (found && found->first == 0) {
            page = found->second;
            at = static_cast<i64>(i);
            continue;
        }
        auto add = AddImmediate(w);
        if (add && add->rd == 0 && add->rn == 0 && at == static_cast<i64>(i) - 1 && i + 1 < words.size()) {
            if (IsBl(words[i + 1])) {
                u64 target = *Branch(words[i + 1], pc + 4);
                u64 value = page + add->imm;
                if (stringMt && value == *stringMt) {
                    createdStrings[target]++;
                } else if (types.Has(value)) {
                    created[target]++;
                }
            }
        }
        if (IsBl(w) && i >= 2) {
            std::set<uint32_t> regs = {words[i - 1] & 31, words[i - 2] & 31};
            if (regs == std::set<uint32_t>{14, 15}) barriers[*Branch(w, pc)]++;
        }
    }
    return {Winner(created, "RhpNewFast"), Winner(createdStrings, "RhNewString"), Winner(barriers, "RhpAssignRef")};
}

// (RhpNewArray, byte[]'s MethodTable), as Compression.Decompress allocates its 4096-byte buffer.
std::pair<u64, u64> NewArray(const Code &code) {
    Body body = code.Function(code.Method("Logic.Compression.Decompress("));
    for (size_t i = 0; i + 3 < body.size(); i++) {
        auto [pc, a] = body[i];
        uint32_t b = body[i + 1].second, c = body[i + 2].second, d = body[i + 3].second;
        auto page = Adrp(a, pc);
        auto add = AddImmediate(b);
        if (page && page->first == 0 && add && add->rd == 0 && add->rn == 0 && (c == 0xD2820001 || c == 0x52820001) &&
            IsBl(d)) {
            return {*Branch(d, pc + 12), page->second + add->imm};
        }
    }
    throw NotFound("Compression.Decompress allocates no 4096-byte array in this build");
}

u64 Exported(const AotFile &aot, const std::string &name) {
    const Section &symbols = aot.SectionNamed(".dynsym");
    const Section &strings = aot.SectionNamed(".dynstr");
    for (u64 at = symbols.off; at < symbols.off + symbols.size; at += 24) {
        uint32_t nameAt = aot.Read<uint32_t>(at);
        u64 value = aot.Read<u64>(at + 8);
        if (value && aot.CString(strings.off + nameAt) == name) return value;
    }
    throw NotFound("the library exports no " + name);
}

struct ReversePInvoke {
    u64 enter, leave, tlsGet, tlsIndex;
};

ReversePInvoke ReversePInvokeOf(const Code &code, u64 jniOnLoad) {
    std::vector<u64> calls = code.Calls(jniOnLoad);
    if (calls.empty()) throw NotFound("JNI_OnLoad makes no call");
    u64 enter = calls[0];
    Body body = code.Function(enter);
    std::optional<u64> tlsIndex, tlsGet, frame;
    for (size_t i = 0; i + 2 < body.size(); i++) {
        auto [pc, a] = body[i];
        uint32_t b = body[i + 1].second, c = body[i + 2].second;
        auto page = Adrp(a, pc);
        auto add = AddImmediate(b);
        if (page && page->first == 0 && add && add->rd == 0 && add->rn == 0 && IsBl(c)) {
            tlsIndex = page->second + add->imm;
            tlsGet = *Branch(c, pc + 8);
            for (size_t j = i + 3; j < body.size(); j++) {
                auto load = Ldr(body[j].second);
                if (load && load->size == 8 && load->rn == 0) {
                    frame = load->offset;
                    break;
                }
            }
            break;
        }
    }
    if (!tlsIndex || !frame) throw NotFound("ReversePInvokeEnter is not the shape expected in this build");
    std::vector<uint32_t> restore = {0xA9402009, static_cast<uint32_t>(0xF9000109 | (*frame / 8) << 10), 0xD65F03C0};
    for (size_t k = 1; k < calls.size(); k++) {
        if (code.Words(calls[k], 3) == restore) return {enter, calls[k], *tlsGet, *tlsIndex};
    }
    throw NotFound("JNI_OnLoad calls no ReversePInvokeReturn in this build");
}

// The P/Invoke transition's parts, for the layer's Blocking: RhpPInvokeReturn, checked against the runtime's PInvoke.S,
// and the two it names (RhpTrapThreads, RhpWaitForGC2).
std::vector<std::pair<std::string, u64>> PInvokeHelpers(const AotFile &aot, u64 pinvokeReturn) {
    u64 at = aot.OffsetOf(pinvokeReturn);
    uint32_t words[8];
    for (int i = 0; i < 8; i++) words[i] = aot.Read<uint32_t>(at + 4 * i);
    if (words[0] != 0xF9400809 || words[1] != 0xD280000A || words[2] != 0xF900252A ||
        (words[3] & 0x9F00001F) != 0x90000009 || (words[4] & 0xFFC003FF) != 0xB9400129 ||
        (words[5] & 0xFF00001F) != 0x35000009 || words[6] != 0xD65F03C0 || (words[7] & 0xFC000000) != 0x14000000) {
        throw NotFound("RhpPInvokeReturn is not at " + Hex(pinvokeReturn) + " in this build");
    }
    uint32_t adrp = words[3];
    i64 imm = (((adrp >> 5) & 0x7FFFF) << 2) | ((adrp >> 29) & 3);
    if (imm & (1 << 20)) imm -= i64(1) << 21;
    u64 page = ((pinvokeReturn + 12) & ~u64(0xFFF)) + (imm << 12);
    u64 trap = page + ((words[4] >> 10) & 0xFFF) * 4;
    i64 branch = words[7] & 0x3FFFFFF;
    if (branch & (1 << 25)) branch -= i64(1) << 26;
    u64 wait = pinvokeReturn + 28 + branch * 4;
    return {{"PInvokeReturn", pinvokeReturn}, {"TrapThreads", trap}, {"WaitForGC2", wait}};
}

std::vector<std::pair<std::string, u64>> PInvokeReturn(const Code &code, const AotFile &aot, u64 jniOnLoad) {
    for (u64 target : code.Calls(jniOnLoad)) {
        try {
            return PInvokeHelpers(aot, target);
        } catch (const NotFound &) {
            continue;
        }
    }
    throw NotFound("JNI_OnLoad calls no RhpPInvokeReturn in this build");
}

u64 FirstCall(const Code &code, const std::string &prefix) {
    std::vector<u64> calls = code.Calls(code.Method(prefix));
    if (calls.empty() || code.Named(calls[0]))
        throw NotFound(prefix + " does not call into the runtime first in this build");
    return calls[0];
}

// (non-GC statics base, GC statics cell, offset of the encoding there), as LogicCarrierAIHandler.LoadFromFB loads the
// encoding for its BinaryReader.
std::tuple<u64, u64, u64> DefaultEncoding(const Code &code) {
    Body body = code.Function(code.Method("Logic.LogicCarrierAIHandler.LoadFromFB("));
    for (size_t i = 0; i < body.size(); i++) {
        auto [pc, w] = body[i];
        if (!IsBl(w) || !StartsWith(code.NameOf(*Branch(w, pc)), "System.IO.BinaryReader..ctor(")) continue;
        std::optional<u64> base, cell, field;
        i64 stop = std::max<i64>(static_cast<i64>(i) - 16, 1);
        for (i64 j = static_cast<i64>(i) - 1; j > stop; j--) {
            auto [pa, a] = body.at(j - 1);
            uint32_t b = body.at(j).second;
            auto page = Adrp(a, pa);
            auto load = Ldr(b);
            auto add = AddImmediate(b);
            if (!cell && page && page->first == 2 && load && load->size == 8 && load->rt == 2 && load->rn == 2) {
                cell = page->second + load->offset;
                auto next = Ldr(body.at(j + 1).second);
                field = next && next->rt == 2 && next->rn == 2 ? std::optional<u64>(next->offset) : std::nullopt;
            }
            if (!base && page && page->first == 0 && add && add->rd == 0 && add->rn == 0 &&
                body.at(j + 1).second == 0xD1002000) {
                base = page->second + add->imm;
            }
        }
        if (base && *base && cell && *cell && field) return {*base, *cell, *field};
    }
    throw NotFound("LogicCarrierAIHandler.LoadFromFB loads no default encoding the way expected in this build");
}

std::pair<u64, u64> SortedListFields(const Code &code) {
    Body body = code.Function(code.Method("System.Collections.Generic.SortedList`2.GetValueAtIndex("));
    std::optional<u64> size, values;
    for (const auto &[pc, w] : body) {
        auto load = Ldr(w);
        if (load && load->rn == 0) {
            if (load->size == 4 && !size) {
                size = load->offset;
            } else if (load->size == 8 && !values) {
                values = load->offset;
            }
        }
        if (size && values) return {*values, *size};
    }
    throw NotFound("SortedList`2.GetValueAtIndex reads no size and values the way expected in this build");
}

std::pair<u64, u64> IntHashSetFields(const Code &code) {
    auto twelve = [](const Body &body) {
        return std::any_of(body.begin(), body.end(),
                           [](const auto &pw) { return (pw.second & 0xFFFFFFE0) == 0x52800180; });
    };
    Body body = code.Function(code.Method("System.Collections.Generic.HashSet`1.CopyTo(", twelve));
    std::optional<u64> entries, count;
    for (const auto &[pc, w] : body) {
        auto load = Ldr(w);
        if (load && load->rn == 0) {
            if (load->size == 8 && !entries) {
                entries = load->offset;
            } else if (load->size == 4 && !count) {
                count = load->offset;
            }
        }
        if (entries && count) return {*entries, *count};
    }
    throw NotFound("HashSet`1<int>.CopyTo reads no entries and count the way expected in this build");
}

std::tuple<u64, u64, u64> BinaryWriterFields(const Code &code, const Ordered<u64, std::string> &types, u64 newFast) {
    auto writerMt = FirstTypeNamed(types, "System.IO.BinaryWriter");
    Body body = code.Function(code.Method("Logic.TcpConnection.GetSendStream("));
    for (size_t i = 0; i + 3 < body.size(); i++) {
        auto [pc, a] = body[i];
        uint32_t b = body[i + 1].second, d = body[i + 3].second;
        auto [pcCall, c] = body[i + 2];
        auto page = Adrp(a, pc);
        auto add = AddImmediate(b);
        if (!(page && page->first == 0 && add && writerMt && page->second + add->imm == *writerMt &&
              Branch(c, pcCall) == std::optional<u64>(newFast))) {
            continue;
        }
        if ((d & 0xFFFFFFE0) != 0xAA0003E0) break;
        int held = int(d & 31);
        std::vector<u64> fields;
        std::optional<u64> cleared;
        for (size_t j = i + 4; j < body.size(); j++) {
            uint32_t w = body[j].second;
            auto field = AddImmediate(w);
            if (field && field->rd == 14 && field->rn == held && fields.size() < 2) fields.push_back(field->imm);
            auto store = Strb(w);
            if (store && store->rn == held) {
                if (store->rt == 31 && !cleared) {
                    cleared = store->offset;
                } else if (cleared && store->offset != *cleared) {
                    if (fields.size() < 2) break;
                    return {fields[0], fields[1], store->offset};
                }
            }
        }
        break;
    }
    throw NotFound("TcpConnection.GetSendStream builds no BinaryWriter the way expected in this build");
}

// ---- The names the finders work by ---------------------------------------------------------------------------------

struct Resolver {
    explicit Resolver(const std::string &library) : aot(library), md(*Blob313(aot)) {
        types = TypeMap(aot, md);
        for (u64 mt : types.keys) mt_[types.values.at(mt)] = mt;
        names = MethodNames(aot, md, types);
        starts = FunctionStarts(aot);
        // The allocators and the write barrier, named for the call sites that use them.
        auto stringMt = FirstTypeNamed(types, "System.String");
        auto [newFast, newString, assign] = ManagedCodeVotes(aot, types, stringMt);
        (void)newString;
        Code code(aot, names, starts);
        u64 array = NewArray(code).first;
        names[newFast] = "RhpNewFast";
        names[array] = "RhpNewArray";
        names[assign] = "RhpAssignRef";
    }

    static std::optional<std::vector<uint8_t>> Blob313(const AotFile &aot) {
        auto blob = aot.Blob(313);
        if (!blob) throw Malformed("the metadata is not in the file");
        return blob;
    }

    // Every method address whose name begins `Type.member`, in address order.
    std::vector<u64> Methods(const std::string &type, const std::string &member) const {
        std::string prefix = type + "." + member;
        std::vector<std::pair<u64, std::string>> found;
        for (const auto &[address, name] : names) {
            if (StartsWith(name, prefix)) found.emplace_back(address, name);
        }
        std::sort(found.begin(), found.end());
        std::vector<u64> out;
        for (const auto &f : found) out.push_back(f.first);
        return out;
    }

    AotFile aot;
    Metadata md;
    Ordered<u64, std::string> types;
    std::map<std::string, u64> mt_;
    std::unordered_map<u64, std::string> names;
    std::vector<u64> starts;
};

// The constructor a call site runs right after RhpNewFast(methodTable) in type.member, for one the maps leave out:
// the last `add x0, xN, #imm` with a page in xN names what was allocated.
u64 ConstructorAfterNew(const Resolver &r, const std::string &type, const std::string &member, u64 methodTable) {
    std::vector<u64> found = r.Methods(type, member);
    if (found.empty()) throw NotFound("no method " + type + "." + member + " in this build");
    Code code(r.aot, r.names, r.starts);
    std::map<int, u64> page;
    bool armed = false;
    for (const auto &[pc, w] : code.Function(found[0])) {
        if (auto adrp = Adrp(w, pc)) {
            page[adrp->first] = adrp->second;
            continue;
        }
        // add x0, xN, #imm with no shift, a page in xN (the listing's "= value" note).
        if ((w & 0xFFC00000) == 0x91000000) {
            int rd = int(w & 31), rn = int((w >> 5) & 31);
            u64 imm = (w >> 10) & 0xFFF;
            bool asMove = imm == 0 && (rd == 31 || rn == 31);
            auto base = page.find(rn);
            if (rd == 0 && !asMove && rn != 31 && base != page.end()) armed = base->second + imm == methodTable;
            continue;
        }
        if (armed && (w & 0xFFFFFC1F) == 0xD63F0000) throw NotFound("an indirect call after the allocation in " + type);
        if (armed && IsBl(w)) {
            u64 target = *Branch(w, pc);
            if (code.NameOf(target) != "RhpNewFast") return target;
        }
    }
    throw NotFound("no constructor call after allocating " + Hex(methodTable) + " in " + type + "." + member);
}

// ---- The index
// ---------------------------------------------------------------------------------------------------------

constexpr u64 ConstantInt32 = 0x11;

i64 SignedConstant(const Reader &reader, u64 at) {
    auto [value, after] = reader.Unsigned(at);
    i64 v = static_cast<i64>(value);
    u64 width = after - at < 5 ? (after - at) * 7 : 32;
    if (after - at < 5 && (value & (u64(1) << (width - 1)))) {
        v -= i64(1) << width;
    } else if (after - at == 5 && (value & 0x80000000)) {
        v -= i64(1) << 32;
    }
    return v;
}

std::string FieldType(const Metadata &md, u64 f) {
    try {
        u64 at = HandleOffset(f);
        at = md.r.Unsigned(at).second;
        at = md.r.Unsigned(at).second;
        u64 signature = md.r.Unsigned(at).first;
        return TypeName(md, md.r.Unsigned(signature).first);
    } catch (const std::exception &) {
        return "?";
    }
}

std::vector<std::string> ParameterList(const std::string &text) {
    std::vector<std::string> params;
    int depth = 0;
    size_t at = 0;
    for (size_t i = 0; i < text.size(); i++) {
        char c = text[i];
        depth += c == '<';
        depth -= c == '>';
        if (c == ',' && depth == 0) {
            params.push_back(text.substr(at, i - at));
            at = i + 1;
        }
    }
    if (!text.empty()) params.push_back(text.substr(at));
    return params;
}

struct CodeSection {
    u64 start;
    std::vector<uint32_t> words;

    std::optional<u64> BlTarget(size_t i) const {
        if (i >= words.size()) return std::nullopt;
        uint32_t w = words[i];
        if ((w & 0xFC000000) != 0x94000000) return std::nullopt;
        i64 imm = w & 0x3FFFFFF;
        if (imm & (1 << 25)) imm -= i64(1) << 26;
        return start + 4 * i + 4 * imm;
    }
    uint32_t At(size_t i) const { return i < words.size() ? words[i] : 0; }
    u64 AdrpAdd(size_t i, uint32_t a, uint32_t b) const {
        u64 pc = start + 4 * i;
        i64 imm = ((a >> 29) & 3) | (((a >> 5) & 0x7FFFF) << 2);
        if (imm & (1 << 20)) imm -= i64(1) << 21;
        return (pc & ~u64(0xFFF)) + (imm << 12) + ((b >> 10) & 0xFFF);
    }
};

std::vector<CodeSection> CodeSections(const AotFile &aot) {
    std::vector<CodeSection> out;
    for (const char *name : {".text", "__managedcode"}) {
        if (!aot.HasSection(name)) continue;
        const Section &s = aot.SectionNamed(name);
        out.push_back({s.addr, aot.SectionWords(s)});
    }
    return out;
}

using Methods = std::vector<std::pair<u64, std::string>>;  // sorted (code, owning type)

const std::string *MethodAt(const Methods &methods, u64 pc) {
    auto after =
        std::upper_bound(methods.begin(), methods.end(), pc, [](u64 value, const auto &m) { return value < m.first; });
    if (after == methods.begin()) return nullptr;
    return &std::prev(after)->second;
}

using InstanceFields = std::map<std::pair<std::string, u64>, std::string>;
using Helpers = std::vector<std::pair<std::string, u64>>;

u64 HelperNamed(const Helpers &helpers, const std::string &name) {
    for (const auto &[n, a] : helpers) {
        if (n == name) return a;
    }
    throw NotFound("no helper " + name);
}

// Generic instantiations (List`1<Logic.LogicGameObject>, ...), which no TypeMap lists, by where constructors put a new
// one: the MethodTable into x0, RhpNewFast, maybe its _items set to the empty array, then a barriered store at an
// offset of `this` (x19), whose field's declared type names it.
std::map<std::string, std::pair<u64, u64>> Instantiations(const Resolver &r, const std::vector<CodeSection> &sections,
                                                          const Methods &methods, const InstanceFields &fields,
                                                          const Helpers &helpers) {
    u64 newFast = HelperNamed(helpers, "RhpNewFast"), assign = HelperNamed(helpers, "RhpAssignRef");
    u64 newArray = HelperNamed(helpers, "RhpNewArray");
    std::map<std::string, std::pair<u64, u64>> found;
    std::set<std::string> clashes;
    for (const CodeSection &s : sections) {
        auto addressInto = [&](size_t i, uint32_t reg) -> std::optional<u64> {
            uint32_t a = s.At(i), b = s.At(i + 1);
            if ((a & 0x9F00001F) != (0x90000000 | reg) || (b & 0xFFC003FF) != (0x91000000 | reg << 5 | reg)) {
                return std::nullopt;
            }
            return s.AdrpAdd(i, a, b);
        };
        size_t n = s.words.size();
        for (size_t i = 2; i + 12 < n; i++) {
            auto allocator = s.BlTarget(i);
            if (allocator != std::optional<u64>(newFast) && allocator != std::optional<u64>(newArray)) continue;
            auto mt = addressInto(i - 2, 0);
            if (!mt || r.types.Has(*mt)) continue;
            u64 empty = 0;
            std::optional<u64> fieldOffset;
            for (size_t j = i + 1; j < i + 12; j++) {
                uint32_t w = s.At(j);
                auto target = s.BlTarget(j);
                if (target && *target != assign) break;
                if (w == 0xF900040E && j >= 2) {
                    empty = addressInto(j - 2, 14).value_or(0);
                } else if ((w & 0xFFC003FF) == 0x9100026E) {
                    if (s.BlTarget(j + 2) == std::optional<u64>(assign) ||
                        s.BlTarget(j + 1) == std::optional<u64>(assign)) {
                        fieldOffset = (w >> 10) & 0xFFF;
                    }
                    break;
                }
            }
            if (!fieldOffset) continue;
            const std::string *owner = MethodAt(methods, s.start + 4 * i);
            if (!owner) continue;
            auto typeName = fields.find({*owner, *fieldOffset});
            if (typeName == fields.end() || typeName->second.empty()) continue;
            const std::string &type = typeName->second;
            if (*allocator == newFast && type.find('<') == std::string::npos) continue;
            if (*allocator == newArray && !(type.size() >= 2 && type.compare(type.size() - 2, 2, "[]") == 0)) continue;
            auto had = found.find(type);
            if (had != found.end() && had->second.first != *mt) clashes.insert(type);
            found.emplace(type, std::make_pair(*mt, empty));
        }
    }
    for (const std::string &type : clashes) found.erase(type);
    return found;
}

// {type: non-GC statics base} for each class whose static constructor the game's code checks for before using its
// statics (`adrp x0; add x0 = base; sub x0, x0, #8; ldar x0, [x0]; cbnz x0`).
std::map<std::string, u64> ClassConstructors(const std::vector<CodeSection> &sections, const Methods &methods,
                                             const std::vector<std::pair<std::string, u64>> &nongcFields,
                                             const std::map<u64, std::set<std::string>> &gcCells) {
    std::map<std::string, u64> nongcStart;
    for (const auto &[type, address] : nongcFields) {
        auto had = nongcStart.find(type);
        nongcStart[type] = had == nongcStart.end() ? address : std::min(address, had->second);
    }
    std::map<u64, std::set<std::string>> byBase, votes, strong;
    for (const auto &[type, address] : nongcStart) byBase[address].insert(type);
    for (const CodeSection &s : sections) {
        auto addressInto = [&](size_t i, std::optional<uint32_t> reg) -> std::optional<u64> {
            uint32_t a = s.At(i), b = s.At(i + 1);
            uint32_t rd = a & 0x1F;
            if (reg && rd != *reg) return std::nullopt;
            if ((a & 0x9F000000) != 0x90000000 || (b & 0xFFC003FF) != (0x91000000 | rd << 5 | rd)) return std::nullopt;
            return s.AdrpAdd(i, a, b);
        };
        size_t n = s.words.size();
        for (size_t i = 0; i + 24 < n; i++) {
            if (s.words[i + 2] != 0xD1002000 || s.words[i + 3] != 0xC8DFFC00 ||
                (s.words[i + 4] & 0xFF00001F) != 0xB5000000) {
                continue;
            }
            auto base = addressInto(i, 0);
            if (!base) continue;
            auto only = byBase.find(*base);
            if (only != byBase.end() && only->second.size() == 1) {
                strong[*base].insert(*only->second.begin());
                continue;
            }
            for (size_t j = i + 5; j < i + 20; j++) {
                auto cell = addressInto(j, std::nullopt);
                if (!cell) continue;
                auto owners = gcCells.find(*cell);
                if (owners != gcCells.end() && owners->second.size() == 1) {
                    strong[*base].insert(*owners->second.begin());
                    break;
                }
            }
            if (const std::string *owner = MethodAt(methods, s.start + 4 * i)) votes[*base].insert(*owner);
        }
    }
    std::set<u64> bases;
    for (const auto &[base, _] : strong) bases.insert(base);
    for (const auto &[base, _] : votes) bases.insert(base);
    std::map<std::string, std::set<u64>> found;
    for (u64 base : bases) {
        auto s = strong.find(base);
        const std::set<std::string> &names = s != strong.end() && !s->second.empty() ? s->second : votes[base];
        if (names.size() == 1) found[*names.begin()].insert(base);
    }
    std::map<std::string, u64> out;
    for (const auto &[type, b] : found) {
        if (b.size() == 1) out[type] = *b.begin();
    }
    return out;
}

// Generic instantiations as constructors put a new one in a field after constructing it: {type: (MethodTable, the
// List`1(int capacity) constructor run on it, else 0)}.
std::map<std::string, std::pair<u64, u64>> ConstructedInstantiations(
    const Resolver &r, const std::vector<CodeSection> &sections, const Methods &methods, const InstanceFields &fields,
    const Helpers &helpers, const std::unordered_map<u64, std::string> &constructors) {
    u64 newFast = HelperNamed(helpers, "RhpNewFast"), assign = HelperNamed(helpers, "RhpAssignRef");
    std::map<std::string, std::pair<u64, u64>> found;
    std::set<std::string> clashes;
    for (const CodeSection &s : sections) {
        size_t n = s.words.size();
        for (size_t i = 2; i + 16 < n; i++) {
            if (s.BlTarget(i) != std::optional<u64>(newFast)) continue;
            uint32_t a = s.words[i - 2], b = s.words[i - 1];
            if ((a & 0x9F00001F) != 0x90000000 || (b & 0xFFC003FF) != 0x91000000) continue;
            u64 mt = s.AdrpAdd(i - 2, a, b);
            if (r.types.Has(mt)) continue;
            std::set<uint32_t> held = {0};
            std::optional<u64> constructed, fieldOffset;
            for (size_t j = i + 1; j < i + 16; j++) {
                uint32_t w = s.At(j);
                auto target = s.BlTarget(j);
                if ((w & 0xFFE0FFE0) == 0xAA0003E0) {
                    uint32_t d = w & 31, src = (w >> 16) & 31;
                    if (held.count(src)) {
                        held.insert(d);
                    } else {
                        held.erase(d);
                    }
                } else if (target) {
                    if (!constructors.count(*target)) break;
                    constructed = target;
                    std::set<uint32_t> kept;
                    for (uint32_t k : held) {
                        if (k >= 19) kept.insert(k);
                    }
                    held = kept;
                } else if ((w & 0xFFC003FF) == 0x9100026E) {
                    uint32_t store = s.At(j + 1);
                    if ((store & 0xFFE0FFFF) == 0xAA0003EF && held.count((store >> 16) & 31) &&
                        s.BlTarget(j + 2) == std::optional<u64>(assign)) {
                        fieldOffset = (w >> 10) & 0xFFF;
                    }
                    break;
                }
            }
            if (!constructed || !fieldOffset) continue;
            const std::string *owner = MethodAt(methods, s.start + 4 * i);
            if (!owner) continue;
            auto typeName = fields.find({*owner, *fieldOffset});
            if (typeName == fields.end() || typeName->second.find('<') == std::string::npos) continue;
            const std::string &type = typeName->second;
            auto had = found.find(type);
            if (had != found.end() && had->second.first != mt) clashes.insert(type);
            bool sized = StartsWith(type, "System.Collections.Generic.List`1<") &&
                         constructors.at(*constructed) == "System.Int32";
            found.emplace(type, std::make_pair(mt, sized ? *constructed : 0));
        }
    }
    for (const std::string &type : clashes) found.erase(type);
    return found;
}

// Generic instantiations as the game passes a new one to a method, by the declared type of the parameter it is
// passed as (Action`1<System.Int32>, given to ClientApplication.ConnectToGameServer).
std::map<std::string, u64> PassedInstantiations(
    const Resolver &r, const std::vector<CodeSection> &sections,
    const std::unordered_map<u64, std::pair<bool, std::vector<std::string>>> &signatures, const Helpers &helpers) {
    u64 newFast = HelperNamed(helpers, "RhpNewFast");
    std::map<std::string, u64> found;
    std::set<std::string> clashes;
    for (const CodeSection &s : sections) {
        std::map<uint32_t, std::pair<u64, size_t>> held;  // register -> (MethodTable, index where it was made)
        auto keepSaved = [&held] {
            for (auto it = held.begin(); it != held.end();) it = it->first >= 19 ? std::next(it) : held.erase(it);
        };
        for (size_t i = 2; i < s.words.size(); i++) {
            uint32_t w = s.words[i];
            if ((w & 0xFC000000) == 0x94000000) {
                u64 target = *s.BlTarget(i);
                if (target == newFast) {
                    uint32_t a = s.words[i - 2], b = s.words[i - 1];
                    std::optional<u64> mt;
                    if ((a & 0x9F00001F) == 0x90000000 && (b & 0xFFC003FF) == 0x91000000) mt = s.AdrpAdd(i - 2, a, b);
                    keepSaved();
                    if (mt && !r.types.Has(*mt)) held[0] = {*mt, i};
                    continue;
                }
                auto signature = signatures.find(target);
                if (signature != signatures.end()) {
                    const auto &[isStatic, params] = signature->second;
                    for (size_t p = 0; p < params.size(); p++) {
                        uint32_t reg = static_cast<uint32_t>(p + (isStatic ? 0 : 1));
                        const std::string &type = params[p];
                        auto in = held.find(reg);
                        if (in != held.end() && type.find('<') != std::string::npos &&
                            type.find('!') == std::string::npos) {
                            u64 mt = in->second.first;
                            auto had = found.find(type);
                            if (had != found.end() && had->second != mt) clashes.insert(type);
                            found.emplace(type, mt);
                        }
                    }
                }
                keepSaved();
            } else if ((w & 0xFFE0FFE0) == 0xAA0003E0) {
                uint32_t d = w & 31, src = (w >> 16) & 31;
                auto in = held.find(src);
                if (in != held.end()) {
                    held[d] = in->second;
                } else {
                    held.erase(d);
                }
            } else if ((w & 0xFC000000) == 0x14000000 || (w & 0xFFFFFC1F) == 0xD65F0000) {
                held.clear();
            }
            for (auto it = held.begin(); it != held.end();)
                it = i - it->second.second < 40 ? std::next(it) : held.erase(it);
        }
    }
    for (const std::string &type : clashes) found.erase(type);
    return found;
}

std::string BaseName(const std::string &path) {
    size_t slash = path.find_last_of('/');
    return slash == std::string::npos ? path : path.substr(slash + 1);
}

}  // namespace

std::string BuildIndex(const std::string &library) {
    try {
        Resolver r(library);
        const AotFile &aot = r.aot;
        Metadata &md = r.md;
        std::vector<std::string> lines;
        Code code(aot, r.names, r.starts);
        u64 byteArray = NewArray(code).second;
        std::vector<u64> mts(r.types.keys);
        std::sort(mts.begin(), mts.end());
        for (u64 mt : mts) lines.push_back("T\t" + Hex(mt) + "\t" + r.types.values.at(mt));
        lines.push_back("T\t" + Hex(byteArray) + "\tSystem.Byte[]");

        // Methods: the InvokeMap named by owning MethodTable, then the stack trace map (framework code).
        std::set<std::tuple<u64, std::string, std::string>> seen;
        for (const InvokeEntry &e : InvokeMap(aot)) {
            const std::string *declaring = r.types.Get(External(aot, e.owner));
            if (!declaring || declaring->empty()) continue;
            Signature s;
            try {
                s = SignatureOf(md, e.method);
            } catch (const std::exception &) {
                continue;
            }
            std::string name = md.Method(e.method).name.value_or("None");
            if (!seen.insert({e.address, *declaring, name}).second) continue;
            lines.push_back("M\t" + Hex(e.address) + "\t" + (s.isStatic ? "1" : "0") + "\t" + *declaring + "\t" + name +
                            "\t" + Join(s.parameters, ",") + "\t" + s.returns);
        }
        for (const StackTraceRow &row : MethodAddresses(aot)) {
            auto declaring = OwnerName(md, row.owner);
            if (!declaring || declaring->empty()) continue;
            u64 convention = 0;
            std::string returns;
            try {
                if (!row.signature) throw Malformed("no signature");
                u64 at = *row.signature, ret;
                std::tie(convention, at) = md.r.Unsigned(at);
                at = md.r.Unsigned(at).second;
                std::tie(ret, at) = md.r.Unsigned(at);
                returns = TypeName(md, ret);
            } catch (const std::exception &) {
                convention = 0;
                returns = "?";
            }
            int isStatic = convention & 0x20 ? 0 : 1;
            if (!row.name) throw Malformed("a stack trace entry with no name");
            std::string name = md.Formatted(*row.name);
            if (!seen.insert({row.address, *declaring, name}).second) continue;
            lines.push_back("M\t" + Hex(row.address) + "\t" + std::to_string(isStatic) + "\t" + *declaring + "\t" +
                            name + "\t" + Join(SignatureParams(md, row.signature), ",") + "\t" + returns);
        }
        // Every declared method, compiled or not.
        std::set<std::tuple<std::string, std::string, std::string>> declared;
        for (const TypeEntry &t : md.AllTypes()) {
            std::vector<u64> methods;
            try {
                methods = md.Type(t.handle).methods;
            } catch (const std::exception &) {
                continue;
            }
            for (u64 m : methods) {
                std::tuple<std::string, std::string, std::string> key;
                try {
                    Signature s = SignatureOf(md, HandleOffset(m));
                    key = {t.full, md.Method(HandleOffset(m)).name.value_or("None"), Join(s.parameters, ",")};
                } catch (const std::exception &) {
                    continue;
                }
                if (declared.insert(key).second) {
                    lines.push_back("D\t" + std::get<0>(key) + "\t" + std::get<1>(key) + "\t" + std::get<2>(key));
                }
            }
        }
        // Constructors the maps leave out, as the game's own code calls them right after allocating.
        {
            const std::string type = "Logic.LogicDataTables";
            auto mt = r.mt_.find(type);
            if (mt == r.mt_.end()) throw NotFound("no type " + type + " in this build");
            u64 address = ConstructorAfterNew(r, "client_lib.ClientApplication", ".ctor(", mt->second);
            lines.push_back("M\t" + Hex(address) + "\t0\t" + type + "\t.ctor\t\tSystem.Void");
        }

        // Fields, by owning MethodTable; a generic type's canonical form is in no TypeMap, so its fields go by the
        // metadata's owner.
        std::unordered_map<u64, std::string> owner;
        for (const TypeEntry &t : md.AllTypes()) {
            for (u64 f : md.Type(t.handle).fields) owner.emplace(HandleOffset(f), t.full);
        }
        for (const FieldMapEntry &e : FieldMap(aot)) {
            const std::string *mapped = r.types.Get(External(aot, e.owner));
            std::string declaring = mapped ? *mapped : "";
            if (declaring.empty()) {
                auto o = owner.find(e.field);
                if (o != owner.end() && o->second.find('`') != std::string::npos) declaring = o->second;
            }
            if (declaring.empty()) continue;
            std::string name = md.FieldName(e.field).value_or("None");
            if ((e.flags & 3) == 0) {
                lines.push_back("F\t" + declaring + "\t" + name + "\tinstance\t" + std::to_string(e.value) + "\t" +
                                FieldType(md, e.field));
            } else if (e.storage == 'i') {
                continue;  // a generic type's static: its storage is per instantiation
            } else if (e.storage == 'n') {
                lines.push_back("F\t" + declaring + "\t" + name + "\tnongc-static\t" + Hex(External(aot, e.cookie)) +
                                "\t0\t" + FieldType(md, e.field));
            } else {
                lines.push_back(
                    "F\t" + declaring + "\t" + name + "\t" + (e.storage == 'g' ? "gc-static" : "thread-static") + "\t" +
                    Hex(External(aot, e.cookie)) + "\t" + std::to_string(e.value) + "\t" + FieldType(md, e.field));
            }
        }

        // Int constants (literal fields are in no map: their values are in the metadata).
        for (const TypeEntry &t : md.AllTypes()) {
            for (u64 f : md.Type(t.handle).fields) {
                u64 at = HandleOffset(f), name, value;
                at = md.r.Unsigned(at).second;
                std::tie(name, at) = md.r.Unsigned(at);
                at = md.r.Unsigned(at).second;
                std::tie(value, at) = md.r.Unsigned(at);
                if (!value) continue;
                auto [kind, where] = Untyped(value);
                if (kind == ConstantInt32) {
                    lines.push_back("C\t" + t.full + "\t" + md.Formatted(name) + "\t" +
                                    std::to_string(SignedConstant(md.r, where)));
                }
            }
        }

        // The runtime's helpers and the framework layouts.
        Helpers helpers;
        {
            auto stringMt = FirstTypeNamed(r.types, "System.String");
            auto [newFast, newString, assign] = ManagedCodeVotes(aot, r.types, stringMt);
            auto [array, byteArrayType] = NewArray(code);
            u64 jniOnLoad = Exported(aot, "JNI_OnLoad");
            ReversePInvoke reverse = ReversePInvokeOf(code, jniOnLoad);
            auto [encodingBase, encodingCell, encodingOffset] = DefaultEncoding(code);
            auto [values, size] = SortedListFields(code);
            auto [entries, count] = IntHashSetFields(code);
            auto [stream, encoding, fastUtf8] = BinaryWriterFields(code, r.types, newFast);
            helpers = {
                {"RhpNewFast", newFast},
                {"RhpNewArray", array},
                {"RhpAssignRef", assign},
                {"RhNewString", newString},
                {"ReversePInvokeEnter", reverse.enter},
                {"ReversePInvokeReturn", reverse.leave},
                {"EnsureClassConstructor", code.Method("System.Runtime.CompilerServices.ClassConstructorRunner."
                                                       "CheckStaticClassConstructionReturnNonGCStaticBase(")},
                {"JNI_OnLoad", jniOnLoad},
                {"RhHandleAlloc", FirstCall(code, "System.Runtime.InteropServices.GCHandle..ctor(System.Object")},
                {"RhHandleFree", FirstCall(code, "System.WeakReference.Finalize(")},
                {"ByteArrayType", byteArrayType},
                {"SortedListValuesField", values},
                {"SortedListSizeField", size},
                {"IntHashSetEntriesField", entries},
                {"IntHashSetCountField", count},
                {"TlsGetAddr", reverse.tlsGet},
                {"ThreadTlsIndex", reverse.tlsIndex},
                {"EncodingNonGcBase", encodingBase},
                {"EncodingGcCell", encodingCell},
                {"EncodingOffset", encodingOffset},
                {"BinaryWriterStreamField", stream},
                {"BinaryWriterEncodingField", encoding},
                {"BinaryWriterFastUtf8Field", fastUtf8},
            };
            for (const auto &part : PInvokeReturn(code, aot, jniOnLoad)) helpers.push_back(part);
        }
        for (const auto &[name, address] : helpers) lines.push_back("H\t" + name + "\t" + Hex(address));

        std::set<std::pair<u64, std::string>> methodSet;
        InstanceFields instanceFields;
        std::vector<std::pair<std::string, u64>> nongcFields;
        std::map<u64, std::set<std::string>> gcCells;
        std::unordered_map<u64, std::pair<bool, std::vector<std::string>>> signatures;
        std::unordered_map<u64, std::string> constructors;
        for (const std::string &line : lines) {
            if (line[0] != 'M' && line[0] != 'F') continue;
            std::vector<std::string> cells = SplitTabs(line);
            if (cells[0] == "M") {
                u64 address = std::stoull(cells[1], nullptr, 16);
                methodSet.emplace(address, cells[3]);
                signatures.emplace(address, std::make_pair(cells[2] == "1", ParameterList(cells[5])));
                if (cells[4] == ".ctor") constructors.emplace(address, cells[5]);
            } else if (cells[3] == "instance") {
                instanceFields[{cells[1], std::stoull(cells[4])}] = cells[5];
            } else if (cells[3] == "nongc-static") {
                nongcFields.emplace_back(cells[1], std::stoull(cells[4], nullptr, 16));
            } else if (cells[3] == "gc-static") {
                gcCells[std::stoull(cells[4], nullptr, 16)].insert(cells[1]);
            }
        }
        Methods methods(methodSet.begin(), methodSet.end());
        std::vector<CodeSection> sections = CodeSections(aot);
        auto stored = Instantiations(r, sections, methods, instanceFields, helpers);
        for (const auto &[type, base] : ClassConstructors(sections, methods, nongcFields, gcCells)) {
            lines.push_back("S\t" + type + "\t" + Hex(base));
        }
        for (const auto &[type, mt] : PassedInstantiations(r, sections, signatures, helpers)) {
            stored.emplace(type, std::make_pair(mt, u64(0)));
        }
        std::map<std::string, u64> sized;
        for (const auto &[type, made] :
             ConstructedInstantiations(r, sections, methods, instanceFields, helpers, constructors)) {
            if (stored.count(type)) continue;
            stored[type] = {made.first, 0};
            if (made.second) sized[type] = made.second;
        }
        for (const auto &[type, made] : stored) {
            auto size = sized.find(type);
            lines.push_back("G\t" + type + "\t" + Hex(made.first) + "\t" + Hex(made.second) +
                            (size != sized.end() ? "\t" + Hex(size->second) : ""));
        }

        std::string text = "# NativeAOT name index, " + BaseName(library) + "\n";
        for (const std::string &line : lines) text += line + "\n";
        return text;
    } catch (const LayerError &) {
        throw;
    } catch (const std::exception &failure) {
        throw LayerError(std::string("could not index ") + library + ": " + failure.what());
    }
}

}  // namespace hslabs::unstable::game
