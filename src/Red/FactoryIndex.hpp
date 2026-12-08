#pragma once

namespace Raw::FactoryIndex
{
constexpr auto LoadFactoryAsync = Core::RawFunc<
    /* addr = */ Red::AddressLib::FactoryIndex_LoadFactoryAsync,
    /* type = */ void (*)(uintptr_t aIndex, Red::ResourcePath aPath, uintptr_t aContext)>();

constexpr auto FindEntry = Core::RawFunc<
    /* addr = */ Red::AddressLib::FactoryIndex_FindEntry,
    /* type = */ uintptr_t (*)(uintptr_t aIndex, Red::CName aName)>();

// Cyberpunk 2.51 inlined ResolveResource: find the entry, then read the path its +0x18 pointer holds
// (empty path when the name is not in the index), as 2.5 did.
inline void ResolveResource(uintptr_t aIndex, Red::ResourcePath& aPath, Red::CName aName)
{
    const auto entry = FindEntry(aIndex, aName);
    aPath = entry ? **reinterpret_cast<Red::ResourcePath**>(entry + 0x18) : Red::ResourcePath{};
}
}
