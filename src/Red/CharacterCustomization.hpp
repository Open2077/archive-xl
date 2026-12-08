#pragma once

#include "Red/AppearanceChanger.hpp"

namespace Red
{
enum class CharacterBodyPartState : uint32_t
{
    Undefined = 0,
    Hidden = 1,
    Visible = 2,
};
}

namespace Raw::CharacterCustomizationHairstyleController
{
constexpr auto OnDetach = Core::RawFunc<
    /* addr = */ Red::AddressLib::CharacterCustomizationHairstyleController_OnDetach,
    /* type = */ void (*)(Red::game::ui::CharacterCustomizationHairstyleController* aComponent, uintptr_t a2)>();

constexpr auto CheckState = Core::RawFunc<
    /* addr = */ Red::AddressLib::CharacterCustomizationHairstyleController_CheckState,
    /* type = */ void (*)(Red::game::ui::CharacterCustomizationHairstyleController* aComponent,
                          Red::CharacterBodyPartState& aHairState)>();
}

namespace Raw::CharacterCustomizationGenitalsController
{
constexpr auto OnAttach = Core::RawFunc<
    /* addr = */ Red::AddressLib::CharacterCustomizationGenitalsController_OnAttach,
    /* type = */ void (*)(Red::game::ui::CharacterCustomizationGenitalsController* aComponent)>();

constexpr auto CheckState = Core::RawFunc<
    /* addr = */ Red::AddressLib::CharacterCustomizationGenitalsController_CheckState,
    /* type = */ void (*)(Red::game::ui::CharacterCustomizationGenitalsController* aComponent,
                          Red::CharacterBodyPartState& aUpperState,
                          Red::CharacterBodyPartState& aBottomState)>();
}

namespace Raw::CharacterCustomizationFeetController
{
// constexpr auto GetOwner = Core::RawFunc<
//     /* addr = */ Red::AddressLib::CharacterCustomizationFeetController_GetOwner,
//     /* type = */ void (*)(Red::game::ui::CharacterCustomizationFeetController* aComponent,
//                           Red::Handle<Red::Entity>& aOwner)>();

// Cyberpunk 2.51 inlined CheckState (lifted / flat states) into UpdateState, which then calls the
// controllers' shared ApplyState virtual (vtable +0x2A8) twice: lifted with the part at +0xD0, then flat with
// the part at +0x120. The two states are always complementary (or both Undefined).
using LiftedPart = Core::OffsetPtr<0xD0, uint8_t>;
using FlatPart = Core::OffsetPtr<0x120, uint8_t>;

constexpr auto UpdateState = Core::RawFunc<
    /* addr = */ Red::AddressLib::CharacterCustomizationFeetController_UpdateState,
    /* type = */ void (*)(Red::game::ui::CharacterCustomizationFeetController* aComponent)>();

// The ApplyState call sites in UpdateState: `call r10` (41 FF D2) at +0x107 (lifted) and +0x176 (flat).
constexpr uintptr_t ApplyLiftedCallOffset = 0x107;
constexpr uintptr_t ApplyFlatCallOffset = 0x176;
}

namespace Raw::CharacterCustomizationController
{
// (controller, state, part data, part info, const WeakHandle<controller>& self) - shared by the controllers.
using ApplyState = uint64_t (*)(Red::ISerializable* aController, Red::CharacterBodyPartState aState, void* aPart,
                                void* aPartInfo, void* aSelf);

constexpr auto ApplyStateFunc = Core::RawFunc<
    /* addr = */ Red::AddressLib::CharacterCustomizationController_ApplyState,
    /* type = */ ApplyState>();
}

namespace Raw::CharacterCustomizationState
{
using HeadGroups = Core::OffsetPtr<0x70, Red::DynArray<Red::gameuiCustomizationGroup>>;
using BodyGroups = Core::OffsetPtr<0x80, Red::DynArray<Red::gameuiCustomizationGroup>>;
using ArmsGroups = Core::OffsetPtr<0x90, Red::DynArray<Red::gameuiCustomizationGroup>>;

constexpr auto GetHeadAppearances1 = Core::RawFunc<
    /* addr = */ Red::AddressLib::CharacterCustomizationState_GetHeadAppearances1,
    /* type = */ void (*)(Red::gameuiICharacterCustomizationState* aState,
                          Red::CName aGroupName, bool aIsFPP,
                          Red::DynArray<Red::AppearanceDescriptor>& aAppearances)>();

constexpr auto GetHeadAppearances2 = Core::RawFunc<
    /* addr = */ Red::AddressLib::CharacterCustomizationState_GetHeadAppearances2,
    /* type = */ void (*)(Red::gameuiICharacterCustomizationState* aState,
                          Red::CName aGroupName, bool aIsFPP,
                          Red::DynArray<Red::AppearanceDescriptor>& aAppearances)>();

constexpr auto GetBodyAppearances1 = Core::RawFunc<
    /* addr = */ Red::AddressLib::CharacterCustomizationState_GetBodyAppearances1,
    /* type = */ void (*)(Red::gameuiICharacterCustomizationState* aState,
                          Red::CName aGroupName, bool aIsFPP,
                          Red::DynArray<Red::AppearanceDescriptor>& aAppearances)>();

constexpr auto GetBodyAppearances2 = Core::RawFunc<
    /* addr = */ Red::AddressLib::CharacterCustomizationState_GetBodyAppearances2,
    /* type = */ void (*)(Red::gameuiICharacterCustomizationState* aState,
                          Red::CName aGroupName, bool aIsFPP,
                          Red::DynArray<Red::AppearanceDescriptor>& aAppearances)>();

constexpr auto GetArmsAppearances1 = Core::RawFunc<
    /* addr = */ Red::AddressLib::CharacterCustomizationState_GetArmsAppearances1,
    /* type = */ void (*)(Red::gameuiICharacterCustomizationState* aState,
                          Red::CName aGroupName, bool aIsFPP,
                          Red::DynArray<Red::AppearanceDescriptor>& aAppearances)>();

constexpr auto GetArmsAppearances2 = Core::RawFunc<
    /* addr = */ Red::AddressLib::CharacterCustomizationState_GetArmsAppearances2,
    /* type = */ void (*)(Red::gameuiICharacterCustomizationState* aState,
                          Red::CName aGroupName, bool aIsFPP,
                          Red::DynArray<Red::AppearanceDescriptor>& aAppearances)>();
}

namespace Raw::CharacterCustomizationSystem
{
using MaleResource = Core::OffsetPtr<0x48, Red::SharedPtr<Red::ResourceToken<Red::gameuiCharacterCustomizationInfoResource>>>;
using FemaleResource = Core::OffsetPtr<0x58, Red::SharedPtr<Red::ResourceToken<Red::gameuiCharacterCustomizationInfoResource>>>;
using StateLock = Core::OffsetPtr<0x70, Red::SharedSpinLock>;
using State = Core::OffsetPtr<0x78, Red::Handle<Red::gameuiCharacterCustomizationState>>;

constexpr auto Initialize = Core::RawFunc<
    /* addr = */ Red::AddressLib::CharacterCustomizationSystem_Initialize,
    /* type = */ void (*)(Red::gameuiICharacterCustomizationSystem* aSystem,
                          Red::Handle<Red::game::Puppet>& aPuppet, bool aIsMale, uintptr_t a4)>();

constexpr auto Uninitialize = Core::RawFunc<
    /* addr = */ Red::AddressLib::CharacterCustomizationSystem_Uninitialize,
    /* type = */ void (*)(Red::gameuiICharacterCustomizationSystem* aSystem)>();

constexpr auto GetResource = Core::RawFunc<
    /* addr = */ Red::AddressLib::CharacterCustomizationSystem_GetResource,
    /* type = */ void (*)(Red::gameuiICharacterCustomizationSystem* aSystem,
                          Red::SharedPtr<Red::ResourceToken<Red::gameuiCharacterCustomizationInfoResource>>& aOut,
                          bool aIsMale)>();

constexpr auto InitializeAppOption = Core::RawFunc<
    /* addr = */ Red::AddressLib::CharacterCustomizationSystem_InitializeAppOption,
    /* type = */ void (*)(Red::gameuiICharacterCustomizationSystem* aSystem,
                          Red::game::ui::CharacterCustomizationPart aPartType,
                          Red::Handle<Red::game::ui::CharacterCustomizationOption>& aOption,
                          Red::SortedUniqueArray<Red::CName>& aStateOptions,
                          Red::Map<Red::CName, Red::Handle<Red::game::ui::CharacterCustomizationOption>>& aUiSlots)>();

constexpr auto InitializeMorphOption = Core::RawFunc<
    /* addr = */ Red::AddressLib::CharacterCustomizationSystem_InitializeMorphOption,
    /* type = */ void (*)(Red::gameuiICharacterCustomizationSystem* aSystem,
                          Red::Handle<Red::game::ui::CharacterCustomizationOption>& aOption,
                          Red::SortedUniqueArray<Red::CName>& aStateOptions,
                          Red::Map<Red::CName, Red::Handle<Red::game::ui::CharacterCustomizationOption>>& aUiSlots)>();

constexpr auto InitializeSwitcherOption = Core::RawFunc<
    /* addr = */ Red::AddressLib::CharacterCustomizationSystem_InitializeSwitcherOption,
    /* type = */ bool (*)(Red::gameuiICharacterCustomizationSystem* aSystem,
                          Red::game::ui::CharacterCustomizationPart aPartType,
                          Red::Handle<Red::game::ui::CharacterCustomizationOption>& aOption,
                          int32_t aCurrentIndex,
                          uint64_t a5,
                          Red::Map<Red::CName, Red::Handle<Red::game::ui::CharacterCustomizationOption>>& aUiSlots)>();
}

namespace Raw::CharacterCustomizationHelper
{
constexpr auto GetHairColor = Core::RawFunc<
    /* addr = */ Red::AddressLib::CharacterCustomizationHelper_GetHairColor,
    /* type = */ void (*)(Red::CName& aOut, Red::WeakHandle<Red::ISerializable>& aSystem, bool aIsMale)>();
}
