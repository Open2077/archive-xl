#pragma once

#include "Red/Entity.hpp"

namespace Red
{
using EntityTemplate = ent::EntityTemplate;
using TemplateAppearance = ent::TemplateAppearance;
using AppearanceDefinition = appearance::AppearanceDefinition;
using AppearancePartOverrides = appearance::AppearancePartOverrides;

struct GarmentAssembler {};

struct GarmentAssemblerState
{
    uintptr_t unk00; // 00
    uintptr_t unk08; // 08
    uintptr_t unk10; // 10
};
RED4EXT_ASSERT_SIZE(GarmentAssemblerState, 0x18);

// Cyberpunk 2.51 removed the Add/AddCustom/Change/ChangeCustom/Remove request structs: their fields are now
// passed in registers to the state primitives (see Raw::GarmentAssemblerState).

struct GarmentProcessingContext
{
    SharedPtr<void> unk00;                               // 00
    DynArray<Handle<ent::IComponent>> components;        // 10
    DynArray<Handle<CMesh>> meshes;                      // 20
    DynArray<Handle<ent::EntityTemplate>> templates;     // 30
    DynArray<ResourcePath> resources;                    // 40
    uint64_t unk50;                                      // 50
    Handle<appearance::AppearanceDefinition> definition; // 58
    EntityInitializeRequest request;                     // 68
    JobHandle job;                                       // 138
    int32_t unk140;                                      // 140
};

struct GarmentLoadingParams
{
    Handle<Entity> entity; // 00
};

// The record of the extraction job (2.5 passed it to ExtractComponentsJob; 2.51 passes its fields).
struct GarmentExtractionParams
{
    Handle<entEntityTemplate> partTemplate;      // 00
    SharedPtr<GarmentProcessingContext> context; // 10
    void* unk20;                                 // 20
};
}

namespace Raw::GarmentAssembler
{
constexpr auto FindState = Core::RawFunc<
    /* addr = */ Red::AddressLib::GarmentAssembler_FindState,
    /* type = */ uintptr_t (*)(uintptr_t, Red::GarmentAssemblerState* aOut, Red::WeakHandle<Red::ent::Entity>&)>();

// Cyberpunk 2.51 inlined ProcessGarment (2.5: (out, a2, a3, params)) into its four callers; this is the job
// builder it called, the same arguments with the job group inserted second. Skipped by the game when the
// garment hook interface global is set (as in 2.5).
using ProcessGarmentJob = Red::SharedPtr<Red::GarmentProcessingContext>& (*)(
    Red::SharedPtr<Red::GarmentProcessingContext>& aProcessor, Red::JobGroup* aJobGroup, uintptr_t a2, uintptr_t a3,
    Red::GarmentLoadingParams* aParams);

constexpr auto ProcessGarmentJobFunc = Core::RawFunc<
    /* addr = */ Red::AddressLib::GarmentAssembler_ProcessGarmentJob,
    /* type = */ ProcessGarmentJob>();

// The four inlined ProcessGarment copies: {caller, offset of the call rel32 to ProcessGarmentJob}.
constexpr std::pair<uint32_t, uintptr_t> ProcessGarmentCallSites[] = {
    {Red::AddressLib::GarmentAssembler_ProcessGarment1, 0x11B},
    {Red::AddressLib::GarmentAssembler_ProcessGarment2, 0x644},
    {Red::AddressLib::GarmentAssembler_RemoveItems2, 0x3DA},
    {Red::AddressLib::GarmentAssembler_ProcessGarment3, 0x5BD},
};

// Cyberpunk 2.51 split the params of ExtractComponentsJob (2.5: (GarmentExtractionParams*, const JobGroup&)):
// (&params->context, params->partTemplate passed BY VALUE - the callee destroys the handle at aPartTemplate -,
// &params->unk20, job group). Declared with a pointer so hooks control the handle's lifetime.
using ExtractComponentsJob = void (*)(Red::SharedPtr<Red::GarmentProcessingContext>* aContext,
                                      Red::Handle<Red::EntityTemplate>* aPartTemplate, void* a3,
                                      const Red::JobGroup& aJobGroup);

constexpr auto ExtractComponentsJobFunc = Core::RawFunc<
    /* addr = */ Red::AddressLib::GarmentAssembler_ExtractComponentsJob,
    /* type = */ ExtractComponentsJob>();

// The 2.5 call site: the job runner, which passes a fresh copy of params->partTemplate.
// 2.51 also calls ExtractComponentsJob from a new linked-template loop (2655672041), which 2.5 did not have.
constexpr std::pair<uint32_t, uintptr_t> ExtractComponentsJobCallSites[] = {
    {Red::AddressLib::GarmentAssembler_ExtractComponentsJobRunner, 0x90},
};

using ProcessMesh = void (*)(Red::GarmentProcessingContext* aProcessor,
                             uint32_t aIndex,
                             const Red::Handle<Red::EntityTemplate>& aPartTemplate,
                             const Red::SharedPtr<Red::ResourceToken<>>& aMeshToken,
                             const Red::Handle<Red::IComponent>& aComponent,
                             const Red::JobGroup& aJobGroup);

constexpr auto ProcessSkinnedMesh = Core::RawFunc<
    /* addr = */ Red::AddressLib::GarmentAssembler_ProcessSkinnedMesh,
    /* type = */ ProcessMesh>();

constexpr auto ProcessMorphedMesh = Core::RawFunc<
    /* addr = */ Red::AddressLib::GarmentAssembler_ProcessMorphedMesh,
    /* type = */ ProcessMesh>();

constexpr auto OnGameDetach = Core::RawFunc<
    /* addr = */ Red::AddressLib::GarmentAssembler_OnGameDetach,
    /* type = */ void (*)(uintptr_t)>();
}

namespace Raw::GarmentAssemblerState
{
// Cyberpunk 2.51 inlined AddItem, AddCustomItem, ChangeItem, ChangeCustomItem and RemoveItem. Each inlined copy
// calls FindState, then these state primitives in the same order as the 2.5 functions:
//   Add:          InsertItem(state, app, hash, offset, a5), then the part insert (custom: ApplyOverrides)
//   Change:       EraseItem(state, hash, a5), a cleanup, InsertItem(state, app, hash, 0, a5), part insert / ApplyOverrides
//   Remove:       EraseItem(state, hash, offset), a cleanup
using InsertItem = bool (*)(Red::GarmentAssemblerState* aState, Red::Handle<Red::AppearanceDefinition>* aAppearance,
                            uint64_t aHash, int32_t aOffset, int32_t a5);
using EraseItem = bool (*)(Red::GarmentAssemblerState* aState, uint64_t aHash, int32_t aOffset);
using ApplyOverrides = bool (*)(Red::GarmentAssemblerState* aState,
                                Red::DynArray<Red::AppearancePartOverrides>* aOverrides, uint64_t aHash, int32_t a4);

constexpr auto InsertItemFunc = Core::RawFunc<
    /* addr = */ Red::AddressLib::GarmentAssemblerState_InsertItem,
    /* type = */ InsertItem>();

constexpr auto EraseItemFunc = Core::RawFunc<
    /* addr = */ Red::AddressLib::GarmentAssemblerState_EraseItem,
    /* type = */ EraseItem>();

constexpr auto ApplyOverridesFunc = Core::RawFunc<
    /* addr = */ Red::AddressLib::GarmentAssemblerState_ApplyOverrides,
    /* type = */ ApplyOverrides>();

// Call sites {caller, offset of the call rel32}, read from the 2.51 disassembly and checked at load.
constexpr std::pair<uint32_t, uintptr_t> AddInsertCallSites[] = {
    {Red::AddressLib::GarmentAssembler_AddItems, 0x266}, // AddCustomItem
    {Red::AddressLib::GarmentAssembler_AddItems, 0x3F2}, // AddItem
};
constexpr std::pair<uint32_t, uintptr_t> ChangeInsertCallSites[] = {
    {Red::AddressLib::GarmentAssembler_ChangeItems, 0x228}, // ChangeCustomItem
    {Red::AddressLib::GarmentAssembler_ChangeItems, 0x37C}, // ChangeItem
};
constexpr std::pair<uint32_t, uintptr_t> RemoveEraseCallSites[] = {
    {Red::AddressLib::GarmentAssembler_RemoveItems1, 0x7D},
    {Red::AddressLib::GarmentAssembler_RemoveItems2, 0x82},
};
constexpr std::pair<uint32_t, uintptr_t> ChangeEraseCallSites[] = {
    {Red::AddressLib::GarmentAssembler_ChangeItems, 0x1F6}, // ChangeCustomItem
    {Red::AddressLib::GarmentAssembler_ChangeItems, 0x34F}, // ChangeItem
};
constexpr std::pair<uint32_t, uintptr_t> OverridesCallSites[] = {
    {Red::AddressLib::GarmentAssembler_AddItems, 0x27F},    // AddCustomItem
    {Red::AddressLib::GarmentAssembler_ChangeItems, 0x240}, // ChangeCustomItem
};
}
