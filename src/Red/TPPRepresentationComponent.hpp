#pragma once

namespace Red
{
// An entry of the affected item list at TPPRepresentationComponent + 0x128 (stride 0x18).
struct TPPAffectedItem
{
    TweakDBID itemID;                 // 00
    WeakHandle<ItemObject> itemObject; // 08
};
RED4EXT_ASSERT_SIZE(TPPAffectedItem, 0x18);
RED4EXT_ASSERT_OFFSET(TPPAffectedItem, itemObject, 0x08);
}

namespace Raw::TPPRepresentationComponent
{
using SlotListener = Core::OffsetPtr<0x148, Red::Handle<Red::game::IAttachmentSlotsListener>>;
using TransactionSystem = Core::OffsetPtr<0x138, Red::ITransactionSystem*>;
using AffectedItemsLock = Core::OffsetPtr<0x120, uint8_t>;
using AffectedItems = Core::OffsetPtr<0x128, Red::DynArray<Red::TPPAffectedItem>>;

constexpr auto OnAttach = Core::RawFunc<
    /* addr = */ Red::AddressLib::TPPRepresentationComponent_OnAttach,
    /* type = */ void (*)(Red::game::TPPRepresentationComponent* aComponent, uintptr_t a2)>();

constexpr auto OnItemEquipped = Core::RawFunc<
    /* addr = */ Red::AddressLib::TPPRepresentationComponent_OnItemEquipped,
    /* type = */ void (*)(Red::game::TPPRepresentationComponent* aComponent, Red::TweakDBID aItemID,
                          Red::TweakDBID aSlotID)>();

constexpr auto OnItemUnequipped = Core::RawFunc<
    /* addr = */ Red::AddressLib::TPPRepresentationComponent_OnItemUnequipped,
    /* type = */ void (*)(Red::game::TPPRepresentationComponent* aComponent, Red::TweakDBID aItemID,
                          Red::TweakDBID aSlotID)>();

constexpr auto InsertAffectedItem = Core::RawFunc<
    /* addr = */ Red::AddressLib::TPPRepresentationComponent_InsertAffectedItem,
    /* type = */ void (*)(Red::DynArray<Red::TPPAffectedItem>* aItems, const Red::TPPAffectedItem* aItem)>();

// The static table of affected slots (AttachmentSlots.Head, AttachmentSlots.Eyes), filled at runtime.
using AffectedSlotsBegin = Core::RawPtr<Red::AddressLib::TPPRepresentationComponent_AffectedSlotsBegin, Red::TweakDBID>;
using AffectedSlotsEnd = Core::RawPtr<Red::AddressLib::TPPRepresentationComponent_AffectedSlotsEnd, Red::TweakDBID>;
}

namespace Raw::RecursiveMutex
{
// The recursive lock guarding the affected item list: owner thread +0, waiters +4 (word), depth +6,
// hand-off flag +7. Lock is a library function; the unlock has no standalone copy in 2.51 (2.5: 3255569257)
// and is rebuilt from it.
constexpr auto Lock = Core::RawFunc<
    /* addr = */ Red::AddressLib::RecursiveMutex_Lock,
    /* type = */ void (*)(uint8_t* aMutex)>();

inline void Unlock(uint8_t* aMutex)
{
    const uint8_t depth = --*reinterpret_cast<volatile uint8_t*>(aMutex + 6);
    if (depth == 0)
    {
        *reinterpret_cast<volatile uint32_t*>(aMutex) = 0;
    }

    const auto waiters = static_cast<int16_t>(
        _InterlockedExchangeAdd16(reinterpret_cast<volatile short*>(aMutex + 4), -1) - 1);
    if (waiters > 0 && depth == 0)
    {
        _InterlockedExchange8(reinterpret_cast<volatile char*>(aMutex + 7), 0);
    }
}
}

namespace Raw::TPPRepresentationComponent
{
// Cyberpunk 2.51 inlined RegisterAffectedItem (2.5: 3037343626) into its callers: lock the list, insert a
// copy of {item ID, weak item object}, unlock - the same steps as the 2.5 function.
inline void RegisterAffectedItem(Red::game::TPPRepresentationComponent* aComponent, Red::TweakDBID aItemID,
                                 const Red::Handle<Red::ItemObject>& aItemObject)
{
    auto* lock = AffectedItemsLock::Ptr(aComponent);
    Red::TPPAffectedItem item{aItemID, aItemObject};

    RecursiveMutex::Lock(lock);
    InsertAffectedItem(AffectedItems::Ptr(aComponent), &item);
    RecursiveMutex::Unlock(lock);
}

// The other half of OnItemUnequipped's inlined branch: remove the first entry with the item ID.
inline void UnregisterAffectedItem(Red::game::TPPRepresentationComponent* aComponent, Red::TweakDBID aItemID)
{
    auto* lock = AffectedItemsLock::Ptr(aComponent);
    auto* items = AffectedItems::Ptr(aComponent);

    RecursiveMutex::Lock(lock);
    for (uint32_t i = 0; i < items->Size(); ++i)
    {
        // The game compares the hash and the length byte only.
        const auto& entryID = (*items)[i].itemID;
        if (entryID.name.hash == aItemID.name.hash && entryID.name.length == aItemID.name.length)
        {
            items->RemoveAt(i);
            break;
        }
    }
    RecursiveMutex::Unlock(lock);
}

// Cyberpunk 2.51 inlined IsAffectedSlot (2.5: 678894266): the same walk of the static slot table.
inline bool IsAffectedSlot(Red::TweakDBID aSlotID)
{
    for (auto* slot = AffectedSlotsBegin::Get(); slot != AffectedSlotsEnd::Get(); ++slot)
    {
        if (slot->name.hash == aSlotID.name.hash && slot->name.length == aSlotID.name.length)
            return true;
    }
    return false;
}
}
