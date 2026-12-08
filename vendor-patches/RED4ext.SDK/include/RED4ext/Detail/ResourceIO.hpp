#pragma once

#include <cstdint>

#include <RED4ext/Detail/AddressHashes.hpp>
#include <RED4ext/Memory/Allocators.hpp>
#include <RED4ext/Relocation.hpp>

namespace RED4ext
{
namespace Detail::ResourceIO
{
/// IO::IOContext::RequestCancel as Cyberpunk 2.51 inlines it.
inline void RequestCancel(void* aContext)
{
    static UniversalRelocPtr<uint32_t> flags(AddressHashes::IO_CancelDisabled);
    if (!aContext || (*flags.GetAddr() & 8) != 0)
        return;
    auto* context = static_cast<uint8_t*>(aContext);
    if (*reinterpret_cast<int64_t*>(context + 0x88) == -1 || context[0x96] != 0)
        return;
    context[0x96] = 1;
    if (auto* job = *reinterpret_cast<void**>(context + 0x38))
    {
        using Notify_t = void (*)(void*);
        (*reinterpret_cast<Notify_t**>(job))[2](job);
    }
}

/// Releases a SharedPtr-held block and frees it on the last strong reference (2.5's DestructUnk38).
inline void ReleaseAndFree(void** aPointer)
{
    using Release_t = bool (*)(void*);
    using Free_t = void (*)(Memory::AllocationResult*);
    static UniversalRelocFunc<Release_t> release(AddressHashes::SharedPtr_ReleaseStrong);
    static UniversalRelocFunc<Free_t> free(AddressHashes::Memory_FreeAllocation);
    if (release(aPointer) && *aPointer)
    {
        Memory::AllocationResult allocation{*aPointer, 0};
        free(&allocation);
    }
}
} // namespace Detail::ResourceIO
} // namespace RED4ext
