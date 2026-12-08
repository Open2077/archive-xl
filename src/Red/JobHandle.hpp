#pragma once

namespace Raw::JobHandle
{
using Dispatcher = Core::RawPtr<Red::AddressLib::JobDispatcher_Instance, void*>;

constexpr auto DispatcherWait = Core::RawFunc<
    /* addr = */ Red::AddressLib::JobDispatcher_Wait,
    /* type = */ bool (*)(void* aDispatcher, Red::JobInternalHandle* aJob, bool a3, uint32_t aTimeout, bool a5)>();

// Cyberpunk 2.51 inlined Wait: the dispatcher wait 2.5 reached through it, with the same arguments.
inline bool Wait(Red::JobHandle& aJob)
{
    return DispatcherWait(Dispatcher::Ref(), aJob.internal, true, 0xFFFFFFFF, true);
}
}
