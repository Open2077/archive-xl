#pragma once

namespace Raw::AISpotPersistentDataArray
{
using MoveItems = Core::RawPtr<Red::AddressLib::AISpotPersistentDataArray_MoveItems, uint8_t>;

constexpr auto ResizeBuffer = Core::RawFunc<
    /* addr = */ Red::AddressLib::DynamicBuffer_ResizeBuffer,
    /* type = */ void (*)(void* aBuffer, uint32_t aCapacity, uint32_t aElementSize, uint32_t aAlignment,
                          void* aMoveFunc)>();

// Cyberpunk 2.51 inlined Reserve: the resize it did, with the same arguments (element 0x20, alignment 8,
// the array's move callback only when the array holds items).
inline void Reserve(Red::SortedArray<Red::AISpotPersistentData>* aArray, uint32_t aCapacity)
{
    ResizeBuffer(aArray, aCapacity, 0x20, 8, aArray->size ? MoveItems::Get() : nullptr);
}
}

namespace Raw::AIWorkspotManager
{
using Spots = Core::OffsetPtr<0x48, Red::SortedArray<Red::AISpotPersistentData>>;

constexpr auto RegisterSpots = Core::RawFunc<
    /* addr = */ Red::AddressLib::AIWorkspotManager_RegisterSpots,
    /* type = */ void (*)(Red::AIWorkspotManager* aManager, const Red::DynArray<Red::AISpotPersistentData>& aSpots)>();
}
