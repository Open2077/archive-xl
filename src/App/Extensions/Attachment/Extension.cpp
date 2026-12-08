#include "Extension.hpp"
#include "App/Extensions/Garment/Extension.hpp"
#include "App/Utils/CallSites.hpp"
#include "Red/ItemObject.hpp"
#include "Red/TweakDB.hpp"

namespace
{
constexpr auto ExtensionName = "EntityAttachment";

constexpr auto HeadSlot = Red::TweakDBID("AttachmentSlots.Head");
constexpr auto FaceSlot = Red::TweakDBID("AttachmentSlots.Eyes");
constexpr auto TorsoSlot = Red::TweakDBID("AttachmentSlots.Torso");
constexpr auto ChestSlot = Red::TweakDBID("AttachmentSlots.Chest");
constexpr auto LegsSlot = Red::TweakDBID("AttachmentSlots.Legs");
constexpr auto FeetSlot = Red::TweakDBID("AttachmentSlots.Feet");
constexpr auto TPPAffectedSlots = {HeadSlot, FaceSlot};

constexpr auto InnerSleevesSuffix = Red::TweakDBID("itemsFactoryAppearanceSuffix.Partial");
constexpr auto HideInnerSleevesTag = Red::CName("hide_T1part");
constexpr auto HideInnerSleevesSuffixValue = "Part";
constexpr auto ShowInnerSleevesSuffixValue = "Full";

constexpr auto EmptyAppearanceName = Red::CName("empty_appearance_default");

// Cyberpunk 2.51: detours on functions that are still out of line but now reached from more places than the
// inlined 2.5 functions were; each one checks its return address (see App/Utils/CallSites.hpp).
struct SlotsUpdateTag {};
struct ApplyStateTag {};

using SlotsUpdateHook = App::CallSites::DirectHook<SlotsUpdateTag, decltype(Raw::AttachmentSlots::Update)::Type>;
using ApplyStateHook = App::CallSites::DirectHook<ApplyStateTag, Raw::CharacterCustomizationController::ApplyState>;

uintptr_t s_lockedUpdateReturn = 0; // the Update call inside the inlined UpdateWithExclusiveLock
uintptr_t s_applyLiftedReturn = 0;  // FeetController::UpdateState, ApplyState(lifted)
uintptr_t s_applyFlatReturn = 0;    // FeetController::UpdateState, ApplyState(flat)

// The flat state ArchiveXL computed with the lifted one, used by the second ApplyState call of the same update.
struct PendingFeetState
{
    void* controller = nullptr;
    Red::CharacterBodyPartState flat = Red::CharacterBodyPartState::Undefined;
};
thread_local PendingFeetState s_pendingFeetState;
}

std::string_view App::AttachmentExtension::GetName()
{
    return ExtensionName;
}

bool App::AttachmentExtension::Load()
{
    HookAfter<Raw::AttachmentSlots::InitializeSlots>(&OnInitializeSlots).OrThrow();
    Hook<Raw::TransactionSystem::IsSlotSpawning>(&OnSlotSpawningCheck).OrThrow();
    HookAfter<Raw::TPPRepresentationComponent::OnAttach>(&OnAttachTPP).OrThrow();
    HookBefore<Raw::TPPRepresentationComponent::OnItemEquipped>(&OnItemEquippedTPP).OrThrow();
    HookBefore<Raw::TPPRepresentationComponent::OnItemUnequipped>(&OnItemUnequippedTPP).OrThrow();
    HookAfter<Raw::CharacterCustomizationHairstyleController::CheckState>(&OnCheckHairState).OrThrow();
    //HookAfter<Raw::CharacterCustomizationGenitalsController::CheckState>(&OnCheckBodyState).OrThrow();
    if (!AttachFeetStateHook())
    {
        LogError("[{}] Cyberpunk 2.51 feet state call sites not found: the feet state override is disabled.",
                 ExtensionName);
    }
    // The suffix override must not run under the slots' exclusive lock (it reads the slots): without the
    // guard on the locked update it is not installed at all.
    if (AttachLockedUpdateHook())
    {
        HookWrap<Raw::AppearanceChanger::GetSuffixValue>(&OnGetSuffixValue).OrThrow();
    }
    else
    {
        LogError("[{}] Cyberpunk 2.51 locked slot update call site not found: the inner sleeves suffix "
                 "override is disabled.", ExtensionName);
    }

    {
        std::unique_lock _(s_slotsMutex);
        s_dependentSlots[TorsoSlot].insert(ChestSlot);
        s_dependentSlots[FeetSlot].insert(LegsSlot);
    }

    return true;
}

bool App::AttachmentExtension::Unload()
{
    Unhook<Raw::AttachmentSlots::InitializeSlots>();
    Unhook<Raw::TransactionSystem::IsSlotSpawning>();
    Unhook<Raw::TPPRepresentationComponent::OnAttach>();
    Unhook<Raw::TPPRepresentationComponent::OnItemEquipped>();
    Unhook<Raw::TPPRepresentationComponent::OnItemUnequipped>();
    Unhook<Raw::CharacterCustomizationHairstyleController::CheckState>();
    // Unhook<Raw::CharacterCustomizationGenitalsController::CheckState>();
    ApplyStateHook::Detach();
    Unhook<Raw::AppearanceChanger::GetSuffixValue>();
    SlotsUpdateHook::Detach();

    return true;
}

void App::AttachmentExtension::OnInitializeSlots(Red::game::AttachmentSlots* aComponent,
                                                 Red::DynArray<Red::TweakDBID>& aSlotIDs)
{
    if (!aSlotIDs.IsEmpty())
    {
// #ifndef NDEBUG
//         const auto entity = Raw::IComponent::Owner::Ptr(aComponent);
//         const auto entityID = Raw::Entity::EntityID::Ptr(entity);
//         LogDebug("[{}] [event=InitializeSlots ent={}]", ExtensionName, entityID->hash);
// #endif

        std::unique_lock _(s_slotsMutex);
        auto tweakDB = Red::TweakDB::Get();

        for (auto& slotID : aSlotIDs)
        {
            auto parentSlotID = Red::GetFlatValue<Red::TweakDBID>({slotID, ".parentSlot"});
            if (parentSlotID)
            {
#ifndef NDEBUG
                auto debugSlotName = Red::ToStringDebug(slotID);
                auto debugParentName = Red::ToStringDebug(parentSlotID);
#endif
                s_extraSlots[parentSlotID].insert(slotID);
                s_baseSlots[slotID] = parentSlotID;
            }

            auto dependencySlotIDs = Red::GetFlatPtr<Red::DynArray<Red::TweakDBID>>({slotID, ".dependencySlots"});
            if (dependencySlotIDs)
            {
                for (const auto dependencySlotID : *dependencySlotIDs)
                {
#ifndef NDEBUG
                    auto debugSlotName = Red::ToStringDebug(slotID);
                    auto debugDependencyName = Red::ToStringDebug(dependencySlotID);
#endif
                    s_dependentSlots[dependencySlotID].insert(slotID);
                }
            }
        }
    }
}

// Cyberpunk 2.51 inlined AttachmentSlots::IsSlotSpawning into this transaction system function, its only caller
// (2.5: the wrapper found the owner's AttachmentSlots and called the hooked function only when there was one).
// The sub-slot checks go through the transaction system functions, which do the 2.5 AttachmentSlots checks on
// the same component; they are only made when the owner has the component, as in 2.5.
bool App::AttachmentExtension::OnSlotSpawningCheck(Red::ITransactionSystem* aSystem, Red::Entity* aOwner,
                                                   Red::TweakDBID aSlotID)
{
#ifndef NDEBUG
    auto debugSlotName = Red::ToStringDebug(aSlotID);
#endif

    bool result = Raw::TransactionSystem::IsSlotSpawning(aSystem, aOwner, aSlotID);

    if (!result)
    {
// #ifndef NDEBUG
//         LogDebug("[{}] [event=SlotSpawningCheck]", ExtensionName);
// #endif

        std::shared_lock _(s_slotsMutex);
        const auto& subSlots = s_extraSlots.find(aSlotID);
        if (subSlots != s_extraSlots.end())
        {
            {
                Red::Handle<Red::game::AttachmentSlots> slots;
                Raw::TransactionSystem::GetAttachmentSlots(aSystem, slots, aOwner);
                if (!slots)
                    return false;
            }

            for (const auto& subSlotID : subSlots->second)
            {
                result = !Raw::TransactionSystem::IsSlotEmpty(aSystem, aOwner, subSlotID)
                         || Raw::TransactionSystem::IsSlotSpawning(aSystem, aOwner, subSlotID);

                if (result)
                    break;
            }
        }
    }

    return result;
}

void App::AttachmentExtension::OnAttachTPP(Red::game::TPPRepresentationComponent* aComponent, uintptr_t)
{
#ifndef NDEBUG
    LogDebug("[{}] [event=AttachTPP]", ExtensionName);
#endif

    auto transactionSystem = Red::GetGameSystem<Red::ITransactionSystem>();

    std::shared_lock _(s_slotsMutex);

    for (const auto slotID : TPPAffectedSlots)
    {
        const auto& subSlots = s_extraSlots.find(slotID);
        if (subSlots != s_extraSlots.end())
        {
            for (const auto& subSlotID : subSlots->second)
            {
                if (!aComponent->affectedAppearanceSlots.Contains(subSlotID))
                {
                    aComponent->affectedAppearanceSlots.PushBack(subSlotID);
                }

                if (aComponent->owner)
                {
#ifndef NDEBUG
                    auto debugSlotName = Red::ToStringDebug(subSlotID);
#endif

                    auto slotData = transactionSystem->FindSlotData(aComponent->owner,
                                                                   [subSlotID](const Red::AttachmentSlotData& aSlotData)
                                                                   {
                                                                       return aSlotData.slotID == subSlotID;
                                                                   });
                    if (slotData && slotData->itemObject)
                    {
                        const auto& itemID = Raw::ItemObject::ItemID::Ref(slotData->itemObject).tdbid;
#ifndef NDEBUG
                        auto debugItemName = Red::ToStringDebug(itemID);
#endif
                        Raw::TPPRepresentationComponent::RegisterAffectedItem(aComponent, itemID, slotData->itemObject);
                    }
                }
            }
        }
    }
}

// 2.5 extended IsAffectedSlot: a sub-slot of Head or Eyes counted as affected. 2.51 inlines the check (a walk of
// the static Head/Eyes table) at the start of OnItemEquipped / OnItemUnequipped, its only callers, so no hook can
// change its result. For such a sub-slot, these run what the inlined branch runs for an affected slot, before
// the original (which then skips it, the slot not being in the table).
bool App::AttachmentExtension::IsExtraAffectedSlot(Red::TweakDBID aSlotID)
{
    if (Raw::TPPRepresentationComponent::IsAffectedSlot(aSlotID))
        return false;

    bool affected = false;
    OnSlotCheckTPP(affected, aSlotID);
    return affected;
}

void App::AttachmentExtension::OnItemEquippedTPP(Red::game::TPPRepresentationComponent* aComponent,
                                                 Red::TweakDBID aItemID, Red::TweakDBID aSlotID)
{
    if (!IsExtraAffectedSlot(aSlotID))
        return;

    // The inlined branch: the item in the slot (transaction system at +0x138, virtual +0x428, owner passed only
    // when it is a game object), registered with the equipped item ID.
    auto transactionSystem = Raw::TPPRepresentationComponent::TransactionSystem::Ref(aComponent);
    if (!transactionSystem)
        return;

    Red::IScriptable* owner = aComponent->owner;
    if (owner && !owner->GetType()->IsA(Red::GetClass<Red::GameObject>()))
    {
        owner = nullptr;
    }

    using GetItemInSlot = bool (*)(Red::ITransactionSystem*, Red::IScriptable*, Red::TweakDBID,
                                   Red::Handle<Red::ItemObject>&);
    auto getItemInSlot = (*reinterpret_cast<GetItemInSlot**>(transactionSystem))[0x428 / sizeof(void*)];

    Red::Handle<Red::ItemObject> itemObject;
    if (getItemInSlot(transactionSystem, owner, aSlotID, itemObject))
    {
        Raw::TPPRepresentationComponent::RegisterAffectedItem(aComponent, aItemID, itemObject);
    }
}

void App::AttachmentExtension::OnItemUnequippedTPP(Red::game::TPPRepresentationComponent* aComponent,
                                                   Red::TweakDBID aItemID, Red::TweakDBID aSlotID)
{
    if (!IsExtraAffectedSlot(aSlotID))
        return;

    Raw::TPPRepresentationComponent::UnregisterAffectedItem(aComponent, aItemID);
}

void App::AttachmentExtension::OnSlotCheckTPP(bool& aAffected, Red::TweakDBID aSlotID)
{
    if (!aAffected)
    {
#ifndef NDEBUG
        auto debugSlotName = Red::ToStringDebug(aSlotID);
#endif

        std::shared_lock _(s_slotsMutex);
        const auto& baseSlot = s_baseSlots.find(aSlotID);
        if (baseSlot != s_baseSlots.end())
        {
            aAffected = (baseSlot.value() == HeadSlot || baseSlot.value() == FaceSlot);
        }
    }
}

void App::AttachmentExtension::OnCheckHairState(Red::game::ui::CharacterCustomizationHairstyleController* aComponent,
                                                Red::CharacterBodyPartState& aHairState)
{
    if (aHairState == Red::CharacterBodyPartState::Hidden)
    {
        auto owner = Red::ToHandle(aComponent->owner);
        if (IsVisualTagActive(owner, HeadSlot, GarmentExtension::ForceHairTag))
        {
            aHairState = Red::CharacterBodyPartState::Visible;
        }
    }
}

void App::AttachmentExtension::OnCheckBodyState(Red::game::ui::CharacterCustomizationGenitalsController* aComponent,
                                                  Red::CharacterBodyPartState& aUpperState,
                                                  Red::CharacterBodyPartState& aBottomState)
{
}

// Cyberpunk 2.51 inlined FeetController::CheckState into UpdateState, which passes the lifted state, then the
// flat state, to the controllers' shared ApplyState virtual. The detour runs OnCheckFeetState (the 2.5 HookAfter
// of CheckState) on the lifted call and applies its flat result on the flat call. Only the two call sites in
// UpdateState are touched (return address and part argument both checked); every other ApplyState call, from
// any controller, passes through.
bool App::AttachmentExtension::AttachFeetStateHook()
{
    using Raw::CharacterCustomizationFeetController::ApplyFlatCallOffset;
    using Raw::CharacterCustomizationFeetController::ApplyLiftedCallOffset;
    constexpr auto UpdateState = Red::AddressLib::CharacterCustomizationFeetController_UpdateState;

    s_applyLiftedReturn = CallSites::ResolveIndirectCall({UpdateState, ApplyLiftedCallOffset}, {0x41, 0xFF, 0xD2});
    s_applyFlatReturn = CallSites::ResolveIndirectCall({UpdateState, ApplyFlatCallOffset}, {0x41, 0xFF, 0xD2});

    if (!s_applyLiftedReturn || !s_applyFlatReturn ||
        !ApplyStateHook::Attach(CallSites::ResolveFunction(Red::AddressLib::CharacterCustomizationController_ApplyState),
                                &OnApplyState))
    {
        s_applyLiftedReturn = 0;
        s_applyFlatReturn = 0;
        return false;
    }

    return true;
}

bool App::AttachmentExtension::AttachLockedUpdateHook()
{
    const auto update = CallSites::ResolveFunction(Red::AddressLib::AttachmentSlots_Update);

    s_lockedUpdateReturn = CallSites::ResolveDirectCall(
        {Red::AddressLib::AttachmentSlots_UpdateLockedCaller, Raw::AttachmentSlots::UpdateLockedCallOffset}, update);

    if (!s_lockedUpdateReturn || !SlotsUpdateHook::Attach(update, &OnLockedSlotsUpdate))
    {
        s_lockedUpdateReturn = 0;
        return false;
    }

    return true;
}

uint64_t App::AttachmentExtension::OnApplyState(Red::ISerializable* aController, Red::CharacterBodyPartState aState,
                                                void* aPart, void* aPartInfo, void* aSelf)
{
    const auto returnAddress = reinterpret_cast<uintptr_t>(_ReturnAddress());

    if (returnAddress == s_applyLiftedReturn &&
        aPart == Raw::CharacterCustomizationFeetController::LiftedPart::Ptr(aController))
    {
        // CheckState gives complementary states: Visible/Hidden, Hidden/Visible, or Undefined for both.
        auto liftedState = aState;
        auto flatState = aState == Red::CharacterBodyPartState::Visible  ? Red::CharacterBodyPartState::Hidden
                         : aState == Red::CharacterBodyPartState::Hidden ? Red::CharacterBodyPartState::Visible
                                                                         : Red::CharacterBodyPartState::Undefined;

        OnCheckFeetState(reinterpret_cast<Red::game::ui::CharacterCustomizationFeetController*>(aController),
                         liftedState, flatState);

        s_pendingFeetState = {aController, flatState};
        aState = liftedState;
    }
    else if (returnAddress == s_applyFlatReturn &&
             aPart == Raw::CharacterCustomizationFeetController::FlatPart::Ptr(aController))
    {
        if (s_pendingFeetState.controller == aController)
        {
            aState = s_pendingFeetState.flat;
        }
        s_pendingFeetState = {};
    }

    return ApplyStateHook::original(aController, aState, aPart, aPartInfo, aSelf);
}

void App::AttachmentExtension::OnCheckFeetState(Red::game::ui::CharacterCustomizationFeetController* aComponent,
                                                Red::CharacterBodyPartState& aLiftedState,
                                                Red::CharacterBodyPartState& aFlatState)
{
    if (aLiftedState != Red::CharacterBodyPartState::Visible)
    {
        auto transactionSystem = Red::GetGameSystem<Red::ITransactionSystem>();
        if (transactionSystem->IsSlotSpawning(aComponent->owner, FeetSlot))
        {
            aLiftedState = Red::CharacterBodyPartState::Visible;
            aFlatState = Red::CharacterBodyPartState::Hidden;
        }
    }

    if (aLiftedState == Red::CharacterBodyPartState::Visible)
    {
        auto owner = Red::ToHandle(aComponent->owner);
        if (IsVisualTagActive(owner, FeetSlot, GarmentExtension::ForceFlatFeetTag))
        {
            aLiftedState = Red::CharacterBodyPartState::Hidden;
            aFlatState = Red::CharacterBodyPartState::Visible;
        }
    }
}

bool App::AttachmentExtension::OnGetSuffixValue(Raw::AppearanceChanger::GetSuffixValuePtr aOriginalFunc,
                                                const Red::ItemID& aItemID, uint64_t a2,
                                                Red::Handle<Red::GameObject>& aOwner,
                                                const Red::TweakDBID& aSuffixRecordID,
                                                Red::CString& aResult)
{
    if (aOwner && a2 && aSuffixRecordID == InnerSleevesSuffix && !s_skipVisualTagCheck)
    {
        aResult = IsVisualTagActive(aOwner, TorsoSlot, HideInnerSleevesTag, aItemID.tdbid)
                      ? HideInnerSleevesSuffixValue
                      : ShowInnerSleevesSuffixValue;
        return true;
    }

    return aOriginalFunc(aItemID, a2, aOwner, aSuffixRecordID, aResult);
}

// Cyberpunk 2.51 inlined UpdateWithExclusiveLock (lock, Update, unlock) into its only caller. 2.5 set the flag
// around that call; here it is set around the Update call made inside the inlined lock block, found by its
// return address. Update's two other callers (not under that lock in 2.5 either) are left alone.
bool App::AttachmentExtension::OnLockedSlotsUpdate(Red::game::AttachmentSlots* aSlots, void* a2, void* a3, void* a4,
                                                   uint8_t a5)
{
    if (reinterpret_cast<uintptr_t>(_ReturnAddress()) != s_lockedUpdateReturn)
        return SlotsUpdateHook::original(aSlots, a2, a3, a4, a5);

    const auto previous = s_skipVisualTagCheck;
    s_skipVisualTagCheck = true;
    const auto result = SlotsUpdateHook::original(aSlots, a2, a3, a4, a5);
    s_skipVisualTagCheck = previous;
    return result;
}

bool App::AttachmentExtension::IsVisualTagActive(Red::Handle<Red::Entity>& aOwner,
                                                 Red::TweakDBID aBaseSlotID, Red::CName aVisualTag,
                                                 Red::TweakDBID aEquippedItemID)
{
    auto transactionSystem = Red::GetGameSystem<Red::ITransactionSystem>();

    if (IsVisualTagActive(transactionSystem, aOwner, aBaseSlotID, aVisualTag, aEquippedItemID))
    {
        return true;
    }
    else
    {
        std::shared_lock _(s_slotsMutex);
        const auto& subSlots = s_extraSlots.find(aBaseSlotID);
        if (subSlots != s_extraSlots.end())
        {
            for (const auto& subSlotID : subSlots->second)
            {
                if (IsVisualTagActive(transactionSystem, aOwner, subSlotID, aVisualTag, aEquippedItemID))
                {
                    return true;
                }
            }
        }
    }

    return false;
}

bool App::AttachmentExtension::IsVisualTagActive(Red::ITransactionSystem* aTransactionSystem,
                                                 Red::Handle<Red::Entity>& aOwner,
                                                 Red::TweakDBID aSlotID, Red::CName aVisualTag,
                                                 Red::TweakDBID aEquippedItemID)
{
    auto slotData = aTransactionSystem->FindSlotData(aOwner,
                                                     [aSlotID](const Red::AttachmentSlotData& aSlotData)
                                                     {
                                                         return aSlotData.slotID == aSlotID;
                                                     });
    if (slotData)
    {
#ifndef NDEBUG
        auto debugSlotName = Red::ToStringDebug(aSlotID);
#endif

        if (slotData->itemObject)
        {
            Red::CName itemAppearance;
            Raw::ItemObject::GetAppearanceName(slotData->itemObject, itemAppearance);

            return itemAppearance && itemAppearance != EmptyAppearanceName &&
                   aTransactionSystem->MatchVisualTag(slotData->itemObject, aVisualTag, false);
        }

//         if (slotData->spawningItemID && slotData->spawningItemID.tdbid != aEquippedItemID)
//         {
// #ifndef NDEBUG
//             auto debugItemName = Red::ToStringDebug(slotData->spawningItemID.tdbid);
//             auto debugEquipppedItemName = Red::ToStringDebug(aEquippedItemID);
// #endif
//
//             return aTransactionSystem->MatchVisualTagByItemID(slotData->spawningItemID, aOwner, aVisualTag);
//         }

//         if (slotData->appearanceItemID)
//         {
// #ifndef NDEBUG
//             auto debugItemName = Red::ToStringDebug(slotData->appearanceItemID.tdbid);
// #endif
//
//             return aTransactionSystem->MatchVisualTagByItemID(slotData->appearanceItemID, aOwner, aVisualTag);
//         }
    }

    return false;
}

Core::Set<Red::TweakDBID> App::AttachmentExtension::GetExtraSlots(Red::TweakDBID aBaseSlotID)
{
    std::shared_lock _(s_slotsMutex);
    const auto& extraSlotsIt = s_extraSlots.find(aBaseSlotID);

    if (extraSlotsIt == s_extraSlots.end())
        return {};

    return extraSlotsIt.value();
}

Core::Set<Red::TweakDBID> App::AttachmentExtension::GetRelatedSlots(Red::TweakDBID aBaseSlotID)
{
    Core::Set<Red::TweakDBID> result;
    result.insert(aBaseSlotID);

    {
        std::shared_lock _(s_slotsMutex);
        const auto& extraSlotsIt = s_extraSlots.find(aBaseSlotID);
        if (extraSlotsIt != s_extraSlots.end())
        {
            const auto& subSlots = extraSlotsIt.value();
            result.insert(subSlots.begin(), subSlots.end());
        }
    }

    return result;
}

Core::Set<Red::TweakDBID> App::AttachmentExtension::GetDependentSlots(Red::TweakDBID aBaseSlotID)
{
    std::shared_lock _(s_slotsMutex);
    const auto& dependentSlotsIt = s_dependentSlots.find(aBaseSlotID);

    if (dependentSlotsIt == s_dependentSlots.end())
        return {};

    return dependentSlotsIt.value();
}
