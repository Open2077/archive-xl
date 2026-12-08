# ArchiveXL 1.28.6 + Open77 (Cyberpunk 2.51)

**Unofficial build for Cyberpunk 2077 2.51 only** (FILEVERSION 3.0.88.65183). On 2.5, use the official 1.28.6.
Branch `open77/1.28.6-cyberpunk-2.51` of [Open2077/archive-xl](https://github.com/Open2077/archive-xl): the
official [1.28.6](https://github.com/psiberx/cp2077-archive-xl/releases/tag/v1.28.6), plus two Open77 changes.
The plugin still reports version 1.28.6. Compared with the official package, only `ArchiveXL.dll` is different, and
this file is added.

## Why

2.51 is a recompile with heavy inlining. 28 of the address-library entries that 1.28.6 uses are gone from it, so 2.5
builds stop the game at start with "Failed to find the address for the hash (1523060616)".

## Changes on top of 1.28.6

- **Patch merge lifetime fix** (`25e35aa`, the Open77 1.28.0-open77.2 fix). `.app` and part patch merges keep
  the extractor that owns their results alive, so an entity removed while its appearance is still loading no
  longer crashes at `ArchiveXL.dll+0xF7342`.
- **Port to 2.51.** Every entry was matched against the 2.51 executable by disassembly:
  - `cb8e566`: patched RED4ext SDK headers in `vendor-patches/`.
  - `330c80d`: the 27 entries that 1.28.0 also used. 3 are new hashes, 2 have new signatures, and 22 were inlined
    and are now replaced by a stable caller or callee hook, or by a small C++ reimplementation.
  - `c5b7e0a`: `ExtensionLoader::AddConfig`, new in 1.28.x, now 3288537620. It is declared but not called.

Hooks that sit on functions 2.51 also calls from new places check their return address against the call sites
of the inlined 2.5 function, and those sites are checked at load. If one does not match, the feature is not
installed and the problem is logged. Notes for each entry are in Open77 `GameBuilds/2.51/port-archivexl-tweakxl.md`
and `port-loaders-1286-1120.md`.

Not verified in game yet: garment overrides, Head/Eyes sub-slot items in TPP, feet states in the character creator,
and entity/part resource patches.

## Building

Same as upstream: `xmake f -m release -y`, then `xmake build -y`.
