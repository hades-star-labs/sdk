# name-index

The reference for the symbol index the SDK makes at start (`src/runtime/name_index.cpp`, the same finders in C++), and
a tool that writes it (`names.tsv`) from the user's own copy of the game's library: every
type's MethodTable, every method with a known code address, every field's offset or static cell, every int constant,
and the runtime's helpers. Nothing here holds an address of any build: each helper is found by what it does in the
library's code (`runtime_finders.py`), and a build where one is not found stops the index rather than writing a wrong
one.

    make index GAME=<folder with libHs.App.Android.so>        writes <folder>/names.tsv
    make index-check GAME=<folder with libHs.App.Android.so>  checks the SDK makes the same index, line for line

A change to a finder here is made in `name_index.cpp` too, and `make index-check` shows both agree.

| File | What it does |
|---|---|
| `index.py` | writes the index |
| `aotfile.py` | reads the ELF file and NativeAOT's module header (ReadyToRunHeader) |
| `metadata.py` | reads NativeAOT's embedded reflection metadata |
| `resolve.py` | names, types, fields and methods by name, for the finders |
| `runtime_finders.py` | finds the runtime's helpers and the framework layouts by what they do |
| `constructors.py` | finds constructors the reflection maps leave out, by their allocation sites |
| `calls.py`, `a64.py` | function bounds and the arm64 instructions the finders read |
| `dis.py` | disassembles one function, naming its calls; for looking, not used by the index |

The index is made from game code and is the user's own: it is never committed or published (`tools/check-repo.sh`).

`metadata.py` reads the format .NET's own reader reads, as `NativeFormatReaderGen.cs` in the .NET runtime
(dotnet/runtime, MIT licence, © .NET Foundation and contributors) defines it.
