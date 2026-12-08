#pragma once

namespace Raw::AttachmentSlots
{
constexpr auto InitializeSlots = Core::RawFunc<
    /* addr = */ Red::AddressLib::AttachmentSlots_InitializeSlots,
    /* type = */ void (*)(Red::game::AttachmentSlots*, Red::DynArray<Red::TweakDBID>&)>();

// Cyberpunk 2.51 inlined UpdateWithExclusiveLock (2.5: lock slots + 0x100, Update, unlock) into its only
// caller, UpdateLockedCaller. Update itself is still a function, also called by two other functions.
constexpr auto Update = Core::RawFunc<
    /* addr = */ Red::AddressLib::AttachmentSlots_Update,
    /* type = */ bool (*)(Red::game::AttachmentSlots* aSlots, void* a2, void* a3, void* a4, uint8_t a5)>();

// The call to Update inside the inlined exclusive-lock block of UpdateLockedCaller (call rel32).
constexpr uintptr_t UpdateLockedCallOffset = 0x1F3;
}

namespace Raw::TransactionSystem
{
// Cyberpunk 2.51 inlined AttachmentSlots::IsSlotEmpty / IsSlotSpawning (2.5: (AttachmentSlots*, TweakDBID))
// into these transaction system functions: find the owner's AttachmentSlots, then the same check under its lock.
// GetAttachmentSlots returns the component handle (empty when the owner has none).
constexpr auto GetAttachmentSlots = Core::RawFunc<
    /* addr = */ Red::AddressLib::TransactionSystem_GetAttachmentSlots,
    /* type = */ Red::Handle<Red::game::AttachmentSlots>* (*)(Red::ITransactionSystem* aSystem,
                                                              Red::Handle<Red::game::AttachmentSlots>& aOut,
                                                              Red::Entity* aOwner)>();

constexpr auto IsSlotEmpty = Core::RawFunc<
    /* addr = */ Red::AddressLib::TransactionSystem_IsSlotEmpty,
    /* type = */ bool (*)(Red::ITransactionSystem* aSystem, Red::Entity* aOwner, Red::TweakDBID aSlotID)>();

constexpr auto IsSlotSpawning = Core::RawFunc<
    /* addr = */ Red::AddressLib::TransactionSystem_IsSlotSpawning,
    /* type = */ bool (*)(Red::ITransactionSystem* aSystem, Red::Entity* aOwner, Red::TweakDBID aSlotID)>();
}
