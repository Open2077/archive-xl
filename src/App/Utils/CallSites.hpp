#pragma once

#include <intrin.h>

// Cyberpunk 2.51 inlined several functions ArchiveXL hooked into their callers. Where ArchiveXL has to hook a
// function that is still out of line but now also reached from other places, it tells its callers apart by the
// return address of the call. The call sites are given as {caller hash, offset of the call instruction}, read from
// the 2.51 disassembly, and checked against the code at load: if a site does not hold the expected call, the
// hook is not installed (the feature fails closed) instead of filtering on a wrong address.
namespace App::CallSites
{
using Site = std::pair<uint32_t, uintptr_t>;

inline uintptr_t ResolveFunction(uint32_t aHash)
{
    return Core::AddressResolver::GetDefault().ResolveAddress(aHash);
}

// Return address of the `call rel32` (E8) at aCaller + aOffset when it calls aTarget, otherwise 0.
inline uintptr_t ResolveDirectCall(const Site& aSite, uintptr_t aTarget)
{
    const auto caller = ResolveFunction(aSite.first);
    if (!caller || !aTarget)
        return 0;

    const auto site = caller + aSite.second;
    const auto* code = reinterpret_cast<const uint8_t*>(site);
    if (code[0] != 0xE8)
        return 0;

    int32_t displacement;
    std::memcpy(&displacement, code + 1, sizeof(displacement));

    const auto returnAddress = site + 5;
    return returnAddress + static_cast<intptr_t>(displacement) == aTarget ? returnAddress : 0;
}

// Return address of an indirect call at aCaller + aOffset whose bytes are aBytes, otherwise 0.
inline uintptr_t ResolveIndirectCall(const Site& aSite, std::initializer_list<uint8_t> aBytes)
{
    const auto caller = ResolveFunction(aSite.first);
    if (!caller)
        return 0;

    const auto site = caller + aSite.second;
    if (std::memcmp(reinterpret_cast<const void*>(site), aBytes.begin(), aBytes.size()) != 0)
        return 0;

    return site + aBytes.size();
}

template<size_t N>
struct ReturnSet
{
    std::array<uintptr_t, N> addresses{};

    [[nodiscard]] bool Contains(uintptr_t aAddress) const noexcept
    {
        for (const auto address : addresses)
        {
            if (address == aAddress)
                return true;
        }
        return false;
    }
};

// Resolves every site; false (and nothing usable) when one of them does not call aTarget.
template<size_t N>
inline bool ResolveDirectCalls(const Site (&aSites)[N], uintptr_t aTarget, ReturnSet<N>& aOut)
{
    for (size_t i = 0; i < N; ++i)
    {
        aOut.addresses[i] = ResolveDirectCall(aSites[i], aTarget);
        if (!aOut.addresses[i])
        {
            aOut.addresses.fill(0);
            return false;
        }
    }
    return true;
}

// A detour installed directly with the hooking driver, so that it is the function the game calls and
// _ReturnAddress() in it is the game's call site. TTag only makes each instantiation distinct.
template<typename TTag, typename TFunc>
struct DirectHook
{
    static inline TFunc original = nullptr;
    static inline uintptr_t target = 0;

    static bool Attach(uintptr_t aTarget, TFunc aDetour)
    {
        if (target || !aTarget)
            return false;

        // The driver writes the trampoline into `original` itself, before the detour can run (as the
        // Core hooking agent does with its own handlers).
        if (!Core::HookingDriver::GetDefault().HookAttach(aTarget, reinterpret_cast<void*>(aDetour),
                                                          reinterpret_cast<void**>(&original)))
        {
            original = nullptr;
            return false;
        }

        target = aTarget;
        return true;
    }

    static void Detach()
    {
        if (!target)
            return;

        if (Core::HookingDriver::GetDefault().HookDetach(target))
        {
            target = 0;
            original = nullptr;
        }
    }
};
}
