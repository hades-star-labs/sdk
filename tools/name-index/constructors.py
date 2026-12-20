"""Finds the constructor a type's allocation site runs, for constructors the reflection maps leave out. Local tooling
only."""


def constructor_after_new(r, type_name, member, method_table):
    """The method a constructor-like call site runs right after RhpNewFast(method_table) in `type_name.member`:
    the constructor of a type the maps leave out."""
    from dis import disassemble
    start = r.methods(type_name, member)[0][0]
    armed = False
    for _, text, note in disassemble(r.aot.path, start, r.names, {}, r.starts):
        if text.startswith("add") and text.split()[1] == "x0," and note.startswith("= "):
            armed = int(note.split()[1], 16) == method_table
        elif text.startswith("bl") and armed:
            target = int(text.split()[1], 16)
            if r.names.get(target) != "RhpNewFast":
                return target
    raise SystemExit(f"no constructor call after allocating {method_table:#x} in {type_name}.{member}")
