#include "Extension.hpp"
#include "App/Extensions/Customization/Extension.hpp"
#include "App/Shared/ResourcePathRegistry.hpp"
#include "App/Utils/CallSites.hpp"
#include "Core/Facades/Container.hpp"
#include "Red/Entity.hpp"
#include "Red/TweakDB.hpp"

namespace
{
constexpr auto ExtensionName = "GarmentOverride";

constexpr auto BodyPartTag = Red::CName("PlayerBodyPart");

constexpr auto DefaultAppearanceName = Red::CName("default");
constexpr auto EmptyAppearanceName = Red::CName("empty_appearance_default");
constexpr auto EmptyAppearancePath = Red::ResourcePath(R"(base\characters\appearances\player\items\empty_appearance.app)");
constexpr auto RandomAppearanceName = Red::CName("random");

constexpr auto EmptyAppearanceTags = {
    std::pair(Red::CName("EmptyAppearance:FPP"), "&FPP"),
    std::pair(Red::CName("EmptyAppearance:Male"), "&Male"),
    std::pair(Red::CName("EmptyAppearance:Female"), "&Female"),
};

constexpr auto AggregatedHeadAppearanceName = Red::CName("AppearanceName1");
constexpr auto DummyAppearancePartPath = Red::ResourcePath(R"(#non_existing_part.ent)");

Red::SharedSpinLock s_dynamicTagsLock;
Core::Map<uint64_t, Core::Vector<Red::CName>> s_dynamicTagsCache;

// Cyberpunk 2.51: the 2.5 hooks were on functions the game now inlines. The replacements hook functions that
// are also reached from other places, so each detour checks its return address against the call sites of the
// inlined 2.5 functions (resolved and verified at load) and only then runs the 2.5 logic.
struct InsertItemTag {};
struct EraseItemTag {};
struct ApplyOverridesTag {};
struct ProcessGarmentTag {};

using InsertItemHook = App::CallSites::DirectHook<InsertItemTag, Raw::GarmentAssemblerState::InsertItem>;
using EraseItemHook = App::CallSites::DirectHook<EraseItemTag, Raw::GarmentAssemblerState::EraseItem>;
using ApplyOverridesHook = App::CallSites::DirectHook<ApplyOverridesTag, Raw::GarmentAssemblerState::ApplyOverrides>;
using ProcessGarmentHook = App::CallSites::DirectHook<ProcessGarmentTag, Raw::GarmentAssembler::ProcessGarmentJob>;

App::CallSites::ReturnSet<2> s_addInsertSites;     // AddItem, AddCustomItem
App::CallSites::ReturnSet<2> s_changeInsertSites;  // ChangeItem, ChangeCustomItem
App::CallSites::ReturnSet<2> s_removeEraseSites;   // the two inlined RemoveItem
App::CallSites::ReturnSet<2> s_changeEraseSites;   // ChangeItem, ChangeCustomItem
App::CallSites::ReturnSet<2> s_overridesSites;     // AddCustomItem, ChangeCustomItem
App::CallSites::ReturnSet<4> s_processGarmentSites; // the four inlined ProcessGarment

inline uintptr_t ReturnAddress(void* aAddress)
{
    return reinterpret_cast<uintptr_t>(aAddress);
}
}

std::string_view App::GarmentExtension::GetName()
{
    return ExtensionName;
}

bool App::GarmentExtension::Load()
{
    HookBefore<Raw::ItemFactoryRequest::LoadAppearance>(&OnLoadAppearanceResource).OrThrow();
    HookBefore<Raw::ItemFactoryAppearanceChangeRequest::LoadAppearance>(&OnChangeAppearanceResource).OrThrow();
    Hook<Raw::EntityTemplate::FindAppearance>(&OnResolveAppearance).OrThrow();
    HookAfter<Raw::AppearanceResource::FindAppearance>(&OnResolveDefinition).OrThrow();
    Hook<Raw::AppearanceChanger::GetSuffixes>(&OnResolveSuffixes).OrThrow();
    HookAfter<Raw::AppearanceNameVisualTagsPreset::GetVisualTags>(&OnGetVisualTags).OrThrow();
    HookAfter<Raw::GarmentAssembler::FindState>(&OnFindState).OrThrow();
    if (!AttachStateHooks())
        throw std::runtime_error("Cyberpunk 2.51 garment state call sites not found, garment overrides disabled.");
    HookWrap<Raw::GarmentAssembler::ProcessSkinnedMesh>(&OnProcessGarmentMesh).OrThrow();
    HookWrap<Raw::GarmentAssembler::ProcessMorphedMesh>(&OnProcessGarmentMesh).OrThrow();
    HookBefore<Raw::GarmentAssembler::OnGameDetach>(&OnGameDetach).OrThrow();
    HookBefore<Raw::AppearanceChanger::RegisterPart>(&OnRegisterPart).OrThrow();
    //Hook<Raw::AppearanceChanger::GetBaseMeshOffset>(&OnGetBaseMeshOffset).OrThrow();
    HookBefore<Raw::AppearanceChanger::ComputePlayerGarment>(&OnComputeGarment).OrThrow();
    HookBefore<Raw::Entity::ReassembleAppearance>(&OnReassembleAppearance).OrThrow();

    s_emptyAppearance = Core::MakeUnique<Red::TemplateAppearance>();
    s_emptyAppearance->name = EmptyAppearanceName;
    s_emptyAppearance->appearanceName = DefaultAppearanceName;
    s_emptyAppearance->appearanceResource = EmptyAppearancePath;

    s_dynamicAppearance = Core::MakeShared<DynamicAppearanceController>(Core::Resolve<ResourcePathRegistry>());
    s_stateManager = Core::MakeUnique<OverrideStateManager>(s_dynamicAppearance);
    s_tagManager = Core::MakeShared<OverrideTagManager>();

    return true;
}

bool App::GarmentExtension::Unload()
{
    Unhook<Raw::ItemFactoryRequest::LoadAppearance>();
    Unhook<Raw::ItemFactoryAppearanceChangeRequest::LoadAppearance>();
    Unhook<Raw::EntityTemplate::FindAppearance>();
    Unhook<Raw::AppearanceResource::FindAppearance>();
    Unhook<Raw::AppearanceChanger::GetSuffixes>();
    Unhook<Raw::AppearanceNameVisualTagsPreset::GetVisualTags>();
    Unhook<Raw::GarmentAssembler::FindState>();
    DetachStateHooks();
    Unhook<Raw::GarmentAssembler::ProcessSkinnedMesh>();
    Unhook<Raw::GarmentAssembler::ProcessMorphedMesh>();
    Unhook<Raw::GarmentAssembler::OnGameDetach>();
    Unhook<Raw::AppearanceChanger::RegisterPart>();
    // Unhook<Raw::AppearanceChanger::GetBaseMeshOffset>();
    Unhook<Raw::AppearanceChanger::ComputePlayerGarment>();
    Unhook<Raw::Entity::ReassembleAppearance>();

    s_dynamicAppearance.reset();
    s_stateManager.reset();
    s_tagManager.reset();

    return true;
}

void App::GarmentExtension::Configure()
{
    std::unique_lock _(s_mutex);
    for (const auto& unit : m_configs)
    {
        for (const auto& tag : unit.tags)
        {
            s_tagManager->DefineTag(tag.first.data(), tag.second);
        }
    }
}

void App::GarmentExtension::OnLoadAppearanceResource(Red::ItemFactoryRequest* aRequest)
{
    auto& entityWeak = Raw::ItemFactoryRequest::Entity::Ref(aRequest);
    auto& templateToken = Raw::ItemFactoryRequest::EntityTemplate::Ref(aRequest);
    auto& appearanceName = Raw::ItemFactoryRequest::AppearanceName::Ref(aRequest);
    auto itemRecord = Raw::ItemFactoryRequest::ItemRecord::Ref(aRequest);

    if (!appearanceName && itemRecord)
    {
        appearanceName = Red::GetFlatValue<Red::CName>({itemRecord->recordID, ".appearanceName"});
    }

    if (PrepareDynamicAppearanceName(entityWeak, templateToken, appearanceName))
    {
        std::unique_lock _(s_mutex);
        if (auto& entityState = s_stateManager->GetEntityState(entityWeak.instance))
        {
#ifndef NDEBUG
            LogDebug("[{}] [event=LoadAppearanceResource entity={}]", ExtensionName, entityState->GetName());
#endif
            if (itemRecord)
            {
                UpdateDynamicAttributes(entityState, itemRecord->recordID);
            }
            else
            {
                UpdateDynamicAttributes(entityState);
            }
        }
    }
}

void App::GarmentExtension::OnChangeAppearanceResource(Red::ItemFactoryAppearanceChangeRequest* aRequest)
{
    auto& entityWeak = Raw::ItemFactoryAppearanceChangeRequest::Entity::Ref(aRequest);
    auto& templateToken = Raw::ItemFactoryAppearanceChangeRequest::EntityTemplate::Ref(aRequest);
    auto& appearanceName = Raw::ItemFactoryAppearanceChangeRequest::AppearanceName::Ref(aRequest);
    auto itemRecord = Raw::ItemFactoryAppearanceChangeRequest::ItemRecord::Ref(aRequest);

    if (!appearanceName && itemRecord)
    {
        appearanceName = Red::GetFlatValue<Red::CName>({itemRecord->recordID, ".appearanceName"});
    }

    if (PrepareDynamicAppearanceName(entityWeak, templateToken, appearanceName))
    {
        std::unique_lock _(s_mutex);
        if (auto& entityState = s_stateManager->GetEntityState(entityWeak.instance))
        {
#ifndef NDEBUG
            LogDebug("[{}] [event=ChangeAppearanceResource entity={}]", ExtensionName, entityState->GetName());
#endif
            if (itemRecord)
            {
                UpdateDynamicAttributes(entityState, itemRecord->recordID);
            }
            else
            {
                UpdateDynamicAttributes(entityState);
            }
        }
    }
}

Red::TemplateAppearance* App::GarmentExtension::OnResolveAppearance(Red::EntityTemplate* aTemplate,
                                                                         Red::CName aSelector)
{
    if (aSelector == EmptyAppearanceName)
        return s_emptyAppearance.get();

    auto* appearance = Raw::EntityTemplate::FindAppearance(aTemplate, aSelector);

    if (!IsUniqueAppearanceName(aSelector))
        return appearance;

    if (s_dynamicAppearance->SupportsDynamicAppearance(aTemplate))
    {
        auto selector = s_dynamicAppearance->ParseAppearance(aSelector);
        if (selector.isDynamic)
        {
            if (selector.context)
            {
                std::unique_lock _(s_mutex);
                if (auto& entityState = s_stateManager->GetEntityState(selector.context))
                {
                    SelectDynamicAppearance(entityState, selector, aTemplate, appearance);
                    return appearance;
                }
            }
            else
            {
                std::unique_lock _(s_mutex);
                if (auto& entityState = s_stateManager->GetFirstEntityState())
                {
                    SelectDynamicAppearance(entityState, selector, aTemplate, appearance);
                    return appearance;
                }
            }
        }
    }

    if (aTemplate->visualTagsSchema && !aTemplate->visualTagsSchema->visualTags.IsEmpty())
    {
        const auto& visualTags = aTemplate->visualTagsSchema->visualTags;
        std::string_view selectorStr = aSelector.ToString();

        for (const auto& tag : EmptyAppearanceTags)
        {
            if (visualTags.Contains(tag.first) && selectorStr.find(tag.second) != std::string_view::npos)
            {
                {
                    std::unique_lock _(s_mutex);
                    aTemplate->appearances.EmplaceBack(*s_emptyAppearance);
                    appearance = &aTemplate->appearances.Back();
                }

                appearance->name = aSelector;
                return appearance;
            }
        }
    }

    return appearance;
}

void App::GarmentExtension::OnResolveDefinition(Red::AppearanceResource* aResource,
                                                     Red::Handle<Red::AppearanceDefinition>* aDefinition,
                                                     Red::CName aSelector, uint32_t a4, uint8_t a5)
{
    if (!*aDefinition)
    {
        auto selector = s_dynamicAppearance->ParseAppearance(aSelector);
        if (selector.isDynamic)
        {
            if (selector.context)
            {
                std::unique_lock _(s_mutex);
                if (auto& entityState = s_stateManager->GetEntityState(selector.context))
                {
                    SelectDynamicAppearance(entityState, selector, aResource, *aDefinition);
                }
            }
            else
            {
                std::unique_lock _(s_mutex);
                if (auto& entityState = s_stateManager->GetFirstEntityState())
                {
                    SelectDynamicAppearance(entityState, selector, aResource, *aDefinition);
                }
            }
        }
        else
        {
            CustomizationExtension::FixCustomizationAppearance(aResource, aDefinition, aSelector);
        }
    }

    if (auto definition = aDefinition->instance)
    {
        if (!definition->partsValues.IsEmpty())
        {
            auto depot = Red::ResourceDepot::Get();
            for (auto i = static_cast<int32_t>(definition->partsValues.Size() - 1); i >= 0; --i)
            {
                if (!depot->ResourceExists(definition->partsValues[i].resource.path))
                {
                    definition->partsValues.RemoveAt(i);
                }
            }
        }
    }
}

void* App::GarmentExtension::OnResolveSuffixes(Red::CString& aResult,
                                                    Red::Handle<Red::GameObject>& aOwner,
                                                    Red::Handle<Red::GameObject>& aOwnerOverride,
                                                    const Red::TweakDBRecord& aItemRecord,
                                                    const Red::ItemID& aItemID)
{
    auto appearanceName = Red::GetFlatValue<Red::CName>({aItemRecord.recordID, ".appearanceName"});
    if (s_dynamicAppearance->IsDynamicAppearanceName(appearanceName))
    {
        if (aResult.Length() > 0)
        {
            aResult = {};
        }
        return &aResult;
    }

    return Raw::AppearanceChanger::GetSuffixes(aResult, aOwner, aOwnerOverride, aItemRecord, aItemID);
}

void App::GarmentExtension::OnGetVisualTags(Red::AppearanceNameVisualTagsPreset* aPreset, Red::ResourcePath aEntityPath,
                                            Red::CName aAppearanceName, Red::TagList& aFinalTags)
{
    if (!aAppearanceName || aAppearanceName == EmptyAppearanceName)
        return;

// #ifndef NDEBUG
//     if (aFinalTags.tags.IsEmpty())
//     {
//         LogDebug("[{}] [event=GetVisualTags ent={} app={}]", ExtensionName, aEntityPath.hash, aAppearanceName.ToString());
//     }
// #endif

    auto cacheKey = Red::FNV1a64(aAppearanceName.ToString(), aEntityPath.hash);

    {
        std::shared_lock _(s_dynamicTagsLock);
        const auto& cachedTagsIt = s_dynamicTagsCache.find(cacheKey);
        if (cachedTagsIt != s_dynamicTagsCache.end())
        {
            for (const auto& tag : cachedTagsIt.value())
            {
                aFinalTags.Add(tag);
            }
            return;
        }
    }

    Core::Vector<Red::CName> dynamicTags;

    auto loader = Red::ResourceLoader::Get();
    auto entityToken = loader->FindToken<Red::ent::EntityTemplate>(aEntityPath);

    if (!entityToken)
    {
        entityToken = loader->LoadAsync<Red::ent::EntityTemplate>(aEntityPath);
        Red::WaitForResource(entityToken, std::chrono::milliseconds(500));
    }

    auto entityTemplate = entityToken->Get();

    if (!entityTemplate)
    {
        for (const auto& tag : dynamicTags)
        {
            aFinalTags.Add(tag);
        }

        std::unique_lock _(s_dynamicTagsLock);
        s_dynamicTagsCache.insert_or_assign(cacheKey, std::move(dynamicTags));
        return;
    }

    if (entityTemplate->visualTagsSchema)
    {
        for (const auto& tag : entityTemplate->visualTagsSchema->visualTags.tags)
        {
            dynamicTags.push_back(tag);
        }
    }

    auto appearanceTemplate = OnResolveAppearance(entityTemplate, aAppearanceName);

    if (!appearanceTemplate)
    {
        for (const auto& tag : dynamicTags)
        {
            aFinalTags.Add(tag);
        }

        std::unique_lock _(s_dynamicTagsLock);
        s_dynamicTagsCache.insert_or_assign(cacheKey, std::move(dynamicTags));
        return;
    }

    auto appearancePath = appearanceTemplate->appearanceResource.path;
    auto appearanceToken = loader->FindToken<Red::appearance::AppearanceResource>(appearancePath);

    if (!appearanceToken)
    {
        appearanceToken = loader->LoadAsync<Red::appearance::AppearanceResource>(appearancePath);
        Red::WaitForResource(appearanceToken, std::chrono::milliseconds(500));
    }

    auto appearanceResource = appearanceToken->Get();

    if (!appearanceResource)
    {
        for (const auto& tag : dynamicTags)
        {
            aFinalTags.Add(tag);
        }

        std::unique_lock _(s_dynamicTagsLock);
        s_dynamicTagsCache.insert_or_assign(cacheKey, std::move(dynamicTags));
        return;
    }

    Red::Handle<Red::AppearanceDefinition> appearanceDefinition;
    Raw::AppearanceResource::FindAppearance(appearanceResource, &appearanceDefinition,
                                            appearanceTemplate->appearanceName, 0, 0);
    OnResolveDefinition(appearanceResource, &appearanceDefinition, appearanceTemplate->appearanceName, 0, 0);

    if (!appearanceDefinition)
    {
        for (const auto& tag : dynamicTags)
        {
            aFinalTags.Add(tag);
        }

        std::unique_lock _(s_dynamicTagsLock);
        s_dynamicTagsCache.insert_or_assign(cacheKey, std::move(dynamicTags));
        return;
    }

    for (const auto& tag : appearanceDefinition->visualTags.tags)
    {
        dynamicTags.push_back(tag);
    }

    for (const auto& tag : dynamicTags)
    {
        aFinalTags.Add(tag);
    }

    std::unique_lock _(s_dynamicTagsLock);
    s_dynamicTagsCache.insert_or_assign(cacheKey, std::move(dynamicTags));
}

void App::GarmentExtension::OnFindState(uintptr_t, Red::GarmentAssemblerState* aState,
                                             Red::WeakHandle<Red::Entity>& aEntityWeak)
{
    if (aState->unk00)
    {
        if (auto entity = aEntityWeak.Lock())
        {
            std::unique_lock _(s_mutex);
            s_stateManager->LinkEntityToPointer(entity, aState->unk00);
        }
    }
}

bool App::GarmentExtension::AttachStateHooks()
{
    using namespace Raw::GarmentAssemblerState;
    using Raw::GarmentAssembler::ProcessGarmentCallSites;

    const auto insertItem = CallSites::ResolveFunction(Red::AddressLib::GarmentAssemblerState_InsertItem);
    const auto eraseItem = CallSites::ResolveFunction(Red::AddressLib::GarmentAssemblerState_EraseItem);
    const auto applyOverrides = CallSites::ResolveFunction(Red::AddressLib::GarmentAssemblerState_ApplyOverrides);
    const auto processGarment = CallSites::ResolveFunction(Red::AddressLib::GarmentAssembler_ProcessGarmentJob);

    // Every call site must hold the expected call before anything is hooked: a wrong filter would silently
    // run the overrides on the wrong path.
    if (!CallSites::ResolveDirectCalls(AddInsertCallSites, insertItem, s_addInsertSites) ||
        !CallSites::ResolveDirectCalls(ChangeInsertCallSites, insertItem, s_changeInsertSites) ||
        !CallSites::ResolveDirectCalls(RemoveEraseCallSites, eraseItem, s_removeEraseSites) ||
        !CallSites::ResolveDirectCalls(ChangeEraseCallSites, eraseItem, s_changeEraseSites) ||
        !CallSites::ResolveDirectCalls(OverridesCallSites, applyOverrides, s_overridesSites) ||
        !CallSites::ResolveDirectCalls(ProcessGarmentCallSites, processGarment, s_processGarmentSites))
    {
        LogError("[{}] The Cyberpunk 2.51 call sites of the garment state functions were not found.", ExtensionName);
        return false;
    }

    if (!InsertItemHook::Attach(insertItem, &OnInsertItem) ||
        !EraseItemHook::Attach(eraseItem, &OnEraseItem) ||
        !ApplyOverridesHook::Attach(applyOverrides, &OnApplyOverrides) ||
        !ProcessGarmentHook::Attach(processGarment, &OnProcessGarment))
    {
        DetachStateHooks();
        return false;
    }

    return true;
}

void App::GarmentExtension::DetachStateHooks()
{
    InsertItemHook::Detach();
    EraseItemHook::Detach();
    ApplyOverridesHook::Detach();
    ProcessGarmentHook::Detach();
}

// Shared by the four inlined Add/Change requests. 2.5 hooked AddItem / AddCustomItem / ChangeItem /
// ChangeCustomItem before their body, which starts with this call; other callers are left alone.
bool App::GarmentExtension::OnInsertItem(Red::GarmentAssemblerState* aState,
                                         Red::Handle<Red::AppearanceDefinition>* aAppearance, uint64_t aHash,
                                         int32_t aOffset, int32_t a5)
{
    const auto returnAddress = ReturnAddress(_ReturnAddress());

    if (aAppearance)
    {
        if (s_addInsertSites.Contains(returnAddress))
        {
            OnAddItem(aState, *aAppearance, aHash, aOffset);
        }
        else if (s_changeInsertSites.Contains(returnAddress))
        {
            OnChangeItem(aState, *aAppearance, aHash);
        }
    }

    return InsertItemHook::original(aState, aAppearance, aHash, aOffset, a5);
}

// The first state call of the inlined RemoveItem and of the inlined ChangeItem / ChangeCustomItem.
bool App::GarmentExtension::OnEraseItem(Red::GarmentAssemblerState* aState, uint64_t aHash, int32_t aOffset)
{
    const auto returnAddress = ReturnAddress(_ReturnAddress());

    if (s_removeEraseSites.Contains(returnAddress))
    {
        OnRemoveItem(aState, aHash);
    }
    else if (s_changeEraseSites.Contains(returnAddress))
    {
        OnChangeEraseItem(aState, aHash);
    }

    return EraseItemHook::original(aState, aHash, aOffset);
}

// The part overrides of the inlined AddCustomItem / ChangeCustomItem (the request field 2.5 read them from).
bool App::GarmentExtension::OnApplyOverrides(Red::GarmentAssemblerState* aState,
                                             Red::DynArray<Red::AppearancePartOverrides>* aOverrides, uint64_t aHash,
                                             int32_t a4)
{
    if (aOverrides && s_overridesSites.Contains(ReturnAddress(_ReturnAddress())))
    {
        OnCustomItemOverrides(aState, aHash, *aOverrides);
    }

    return ApplyOverridesHook::original(aState, aOverrides, aHash, a4);
}

void App::GarmentExtension::OnAddItem(Red::GarmentAssemblerState* aState,
                                      Red::Handle<Red::AppearanceDefinition>& aAppearance, uint64_t aHash,
                                      int32_t aOffset)
{
    std::unique_lock _(s_mutex);
    if (auto& entityState = s_stateManager->FindEntityState(aState->unk00))
    {
#ifndef NDEBUG
        LogDebug("[{}] [event=AddItem entity={} item={} app={}]",
                 ExtensionName, entityState->GetName(), aHash, aAppearance->name.ToString());
#endif

        UpdatePartAttributes(entityState, aAppearance);
        RegisterOffsetOverrides(entityState, aHash, aAppearance, aOffset);
        RegisterComponentOverrides(entityState, aHash, aAppearance);
    }
}

void App::GarmentExtension::OnChangeItem(Red::GarmentAssemblerState* aState,
                                         Red::Handle<Red::AppearanceDefinition>& aAppearance, uint64_t aHash)
{
    std::unique_lock _(s_mutex);
    if (auto& entityState = s_stateManager->FindEntityState(aState->unk00))
    {
#ifndef NDEBUG
        LogDebug("[{}] [event=ChangeItem entity={} item={} app={}]",
                 ExtensionName, entityState->GetName(), aHash, aAppearance->name.ToString());
#endif

        UpdatePartAttributes(entityState, aAppearance);
        RegisterComponentOverrides(entityState, aHash, aAppearance);
    }
}

void App::GarmentExtension::OnCustomItemOverrides(Red::GarmentAssemblerState* aState, uint64_t aHash,
                                                  Red::DynArray<Red::AppearancePartOverrides>& aOverrides)
{
    std::unique_lock _(s_mutex);
    if (auto& entityState = s_stateManager->FindEntityState(aState->unk00))
    {
        RegisterComponentOverrides(entityState, aHash, aOverrides);
    }
}

void App::GarmentExtension::OnChangeEraseItem(Red::GarmentAssemblerState* aState, uint64_t aHash)
{
    std::unique_lock _(s_mutex);
    if (auto& entityState = s_stateManager->FindEntityState(aState->unk00))
    {
        UnregisterComponentOverrides(entityState, aHash);
    }
}

// 2.5 locked the entity from the request and used GetEntityState. The inlined RemoveItem calls FindState
// first, whose hook links the entity's state to aState->unk00 (creating it if needed), so the lookup by
// pointer finds the same state.
void App::GarmentExtension::OnRemoveItem(Red::GarmentAssemblerState* aState, uint64_t aHash)
{
    std::unique_lock _(s_mutex);
    if (auto& entityState = s_stateManager->FindEntityState(aState->unk00))
    {
#ifndef NDEBUG
        LogDebug("[{}] [event=RemoveItem entity={} item={}]", ExtensionName, entityState->GetName(), aHash);
#endif

        UnregisterOffsetOverrides(entityState, aHash);
        UnregisterComponentOverrides(entityState, aHash);
    }
}

void App::GarmentExtension::OnRegisterPart(uintptr_t, Red::Handle<Red::EntityTemplate>& aPart,
                                                Red::Handle<Red::ComponentsStorage>& aComponentStorage,
                                                Red::Handle<Red::AppearanceDefinition>& aAppearance)
{
#ifndef NDEBUG
    LogDebug("[{}] [event=RegisterPart part={}]", ExtensionName, aPart->path.hash);
#endif

    std::unique_lock _(s_mutex);
    UpdatePartAssignments(aComponentStorage->components, aPart->path);
}

// 2.5 hooked ProcessGarment, which 2.51 inlines into four callers. Those copies call this job builder, which is
// also called by two functions 2.5 did not route through ProcessGarment: only the four copies run the logic.
Red::SharedPtr<Red::GarmentProcessingContext>& App::GarmentExtension::OnProcessGarment(
    Red::SharedPtr<Red::GarmentProcessingContext>& aProcessor, Red::JobGroup* aJobGroup, uintptr_t a2, uintptr_t a3,
    Red::GarmentLoadingParams* aParams)
{
    if (!aParams || !s_processGarmentSites.Contains(ReturnAddress(_ReturnAddress())))
        return ProcessGarmentHook::original(aProcessor, aJobGroup, a2, a3, aParams);

    std::unique_lock _(s_mutex);
    if (auto& entityState = s_stateManager->FindEntityState(aParams->entity))
    {
#ifndef NDEBUG
        LogDebug("[{}] [event=ProcessGarment entity={}]", ExtensionName, entityState->GetName());
#endif

        UpdateDynamicAttributes(entityState);
    }

    auto& result = ProcessGarmentHook::original(aProcessor, aJobGroup, a2, a3, aParams);

    s_stateManager->LinkEntityToAssembler(aParams->entity, aProcessor);

    return result;
}

void App::GarmentExtension::OnProcessGarmentMesh(Raw::GarmentAssembler::ProcessMesh aCallback,
                                                 Red::GarmentProcessingContext* aProcessor, uint32_t aIndex,
                                                 const Red::Handle<Red::EntityTemplate>& aPartTemplate,
                                                 const Red::SharedPtr<Red::ResourceToken<>>& aMeshToken,
                                                 const Red::Handle<Red::IComponent>& aComponent,
                                                 const Red::JobGroup& aJobGroup)
{
    std::unique_lock _(s_mutex);
    if (auto& entityState = s_stateManager->FindEntityState(aProcessor))
    {
        if (entityState->ApplyDynamicAppearance(aComponent, aPartTemplate->path))
        {
#ifndef NDEBUG
            LogDebug("[{}] [event=ProcessGarmentMesh entity={} comp={}]", ExtensionName, entityState->GetName(), aComponent->name.ToString());
#endif
            // if (aMeshToken->IsFailed())
            // {
                auto meshToken = ComponentWrapper(aComponent).LoadResourceToken(false);
                if (meshToken->IsFinished())
                {
                    aCallback(aProcessor, aIndex, aPartTemplate, meshToken, aComponent, aJobGroup);
                }
                else
                {
                    Red::JobQueue jobQueue{aJobGroup};
                    jobQueue.Wait(meshToken->job);
                    jobQueue.Dispatch([aCallback, aProcessor, aIndex, aPartTemplate, meshToken, aComponent](const Red::JobGroup& aJobGroup) {
                        aCallback(aProcessor, aIndex, aPartTemplate, meshToken, aComponent, aJobGroup);
                    });
                }
                return;
            // }
        }
    }

    aCallback(aProcessor, aIndex, aPartTemplate, aMeshToken, aComponent, aJobGroup);
}

// int32_t App::GarmentOverrideExtension::OnGetBaseMeshOffset(Red::Handle<Red::IComponent>& aComponent,
//                                                         Red::Handle<Red::EntityTemplate>& aTemplate)
// {
//     auto offset = Raw::AppearanceChanger::GetBaseMeshOffset(aComponent, aTemplate);
//
//     if (s_garmentOffsetsEnabled)
//     {
//         if (offset >= -1000)
//         {
//             offset %= 1000;
//
// #ifndef NDEBUG
//             LogDebug("[{}] [event=GetBaseMeshOffset comp={} offset={}]", ExtensionName, aComponent->name.ToString(), offset);
// #endif
//         }
//     }
//
//     return offset;
// }

void App::GarmentExtension::OnComputeGarment(uintptr_t, Red::Handle<Red::Entity>& aEntity,
                                              Red::DynArray<int32_t>& aOffsets,
                                              Red::SharedPtr<Red::GarmentProcessingContext>& aData,
                                              uintptr_t, uintptr_t, uintptr_t, bool)
{
    std::unique_lock _(s_mutex);
    if (auto& entityState = s_stateManager->FindEntityState(aEntity))
    {
#ifndef NDEBUG
        LogDebug("[{}] [event=ComputeGarment entity={}]",
                 ExtensionName, entityState->GetName());
#endif

        UpdatePartAssignments(entityState, aData->components, aData->resources);
        UpdateDynamicAttributes(entityState);

        ApplyDynamicAppearance(entityState, aData->components);
        ApplyComponentOverrides(entityState, aData->components, false);
        ApplyOffsetOverrides(entityState, aOffsets, aData->resources);

        PatchHeadGarmentOverrides(entityState, aData->definition);
    }
}

void App::GarmentExtension::OnReassembleAppearance(Red::Entity* aEntity, uintptr_t, uintptr_t, uintptr_t,
                                                        uintptr_t, uintptr_t)
{
    std::unique_lock _(s_mutex);
    if (auto& entityState = s_stateManager->FindEntityState(aEntity))
    {
#ifndef NDEBUG
        LogDebug("[{}] [event=ReassembleAppearance entity={}]",
                 ExtensionName, entityState->GetName());
#endif

        UpdateDynamicAttributes(entityState);

        ApplyDynamicAppearance(entityState);
        ApplyComponentOverrides(entityState, true);
    }
}

void App::GarmentExtension::OnGameDetach()
{
    std::unique_lock _(s_mutex);
    s_stateManager->ClearStates();
}

void App::GarmentExtension::RegisterOffsetOverrides(Core::SharedPtr<EntityState>& aEntityState, uint64_t aHash,
                                                         Red::Handle<Red::AppearanceDefinition>& aApperance,
                                                         int32_t aOffset)
{
    for (const auto& partValue : aApperance->partsValues)
    {
        aEntityState->AddOffsetOverride(aHash, partValue.resource.path, aOffset);
    }
}

void App::GarmentExtension::RegisterComponentOverrides(Core::SharedPtr<EntityState>& aEntityState, uint64_t aHash,
                                                       Red::Handle<Red::AppearanceDefinition>& aApperance)
{
    RegisterComponentOverrides(aEntityState, aHash, aApperance->partsOverrides);

    for (const auto& visualTag : aApperance->visualTags.tags)
    {
        for (auto& [componentName, chunkMask] : s_tagManager->GetOverrides(visualTag))
        {
            aEntityState->AddChunkMaskOverride(aHash, componentName, chunkMask.mask, chunkMask.set);
        }
    }
}

void App::GarmentExtension::RegisterComponentOverrides(Core::SharedPtr<EntityState>& aEntityState, uint64_t aHash,
                                                       Red::DynArray<Red::AppearancePartOverrides>& aOverrides)
{
    for (const auto& partOverrides : aOverrides)
    {
        if (!partOverrides.partResource.path)
        {
            for (const auto& componentOverride : partOverrides.componentsOverrides)
            {
                aEntityState->AddChunkMaskOverride(aHash, componentOverride.componentName, componentOverride.chunkMask);
                aEntityState->AddAppearanceOverride(aHash, componentOverride.componentName, componentOverride.meshAppearance);
            }
        }
    }
}

void App::GarmentExtension::UnregisterOffsetOverrides(Core::SharedPtr<EntityState>& aEntityState, uint64_t aHash)
{
    aEntityState->RemoveOffsetOverrides(aHash);
}

void App::GarmentExtension::UnregisterComponentOverrides(Core::SharedPtr<EntityState>& aEntityState, uint64_t aHash)
{
    aEntityState->RemoveChunkMaskOverrides(aHash);
    aEntityState->RemoveAppearanceOverrides(aHash);
}

void App::GarmentExtension::UpdatePartAttributes(Core::SharedPtr<EntityState>& aEntityState,
                                                      Red::Handle<Red::AppearanceDefinition>& aApperance)
{
    for (const auto& partValue : aApperance->partsValues)
    {
        aEntityState->LinkPartToAppearance(partValue.resource.path, aApperance->name);
    }
}

void App::GarmentExtension::UpdatePartAssignments(Red::DynArray<Red::Handle<Red::IComponent>>& aComponents,
                                                       Red::ResourcePath aPartResource)
{
    for (auto i = 0; i < aComponents.Size(); ++i)
    {
        s_stateManager->LinkComponentToPart(aComponents[i], aPartResource);
    }
}

void App::GarmentExtension::UpdatePartAssignments(Core::SharedPtr<App::EntityState>& aEntityState,
                                                       Red::DynArray<Red::Handle<Red::IComponent>>& aComponents,
                                                       Red::DynArray<Red::ResourcePath>& aPartResources)
{
    for (auto i = 0; i < aComponents.Size(); ++i)
    {
        aEntityState->LinkComponentToPart(aComponents[i], aPartResources[i]);
    }
}

bool App::GarmentExtension::PrepareDynamicAppearanceName(Red::WeakHandle<Red::Entity>& aEntity,
                                                              Red::ResourceTokenPtr<Red::EntityTemplate>& aTemplateToken,
                                                              Red::CName& aAppearanceName)
{
    if (IsUniqueAppearanceName(aAppearanceName) &&
        s_dynamicAppearance->SupportsDynamicAppearance(aTemplateToken->resource) &&
        s_dynamicAppearance->IsDynamicAppearanceName(aAppearanceName))
    {
        s_dynamicAppearance->MarkDynamicAppearanceName(aAppearanceName, aEntity.instance);
        return true;
    }

    return false;
}

void App::GarmentExtension::SelectDynamicAppearance(Core::SharedPtr<App::EntityState>& aEntityState,
                                                        App::DynamicAppearanceName& aSelector,
                                                        Red::EntityTemplate* aResource,
                                                        Red::TemplateAppearance*& aAppearance)
{
    aEntityState->SelectDynamicAppearance(aSelector, aResource, aAppearance);
}

void App::GarmentExtension::SelectDynamicAppearance(Core::SharedPtr<EntityState>& aEntityState,
                                                         DynamicAppearanceName& aSelector,
                                                         Red::AppearanceResource* aResource,
                                                         Red::Handle<Red::AppearanceDefinition>& aDefinition)
{
    aEntityState->SelectDynamicAppearance(aSelector, aResource, aDefinition);
}

void App::GarmentExtension::ApplyDynamicAppearance(Core::SharedPtr<EntityState>& aEntityState,
                                                        Red::DynArray<Red::Handle<Red::IComponent>>& aComponents)
{
    aEntityState->ToggleConditionalComponents(aComponents);

    for (auto& component : aComponents)
    {
        aEntityState->ApplyDynamicAppearance(component);
    }
}

void App::GarmentExtension::ApplyDynamicAppearance(Core::SharedPtr<EntityState>& aEntityState)
{
    ApplyDynamicAppearance(aEntityState, aEntityState->GetEntity()->components);
}

void App::GarmentExtension::ApplyComponentOverrides(Core::SharedPtr<EntityState>& aEntityState, bool aForceUpdate)
{
    ApplyComponentOverrides(aEntityState, aEntityState->GetEntity()->components, aForceUpdate);
}

void App::GarmentExtension::ApplyComponentOverrides(Core::SharedPtr<EntityState>& aEntityState,
                                                         Red::DynArray<Red::Handle<Red::IComponent>>& aComponents,
                                                         bool aForceUpdate)
{
    for (auto& component : aComponents)
    {
        auto isAppearnceUpdated = aEntityState->ApplyAppearanceOverride(component);
        auto isChunkMaskUpdated = aEntityState->ApplyChunkMaskOverride(component);

        if (aForceUpdate && (isAppearnceUpdated || isChunkMaskUpdated))
        {
            ComponentWrapper wrapper{component};
            if (wrapper.IsMeshComponent() /*&& !wrapper.IsGarmentComponent()*/)
            {
                Raw::IComponent::UpdateRenderer(component);
            }
        }
    }

#ifndef NDEBUG
    if (!aForceUpdate)
    {
        auto index = 0;
        for (auto& component : aComponents)
        {
            auto wrapper = ComponentWrapper(component);

            if (wrapper.IsMeshComponent())
            {
                LogDebug("[{}] [index={} component={} type={} enabled={} app={} chunks={:064b}]",
                         ExtensionName,
                         index,
                         component->name.ToString(),
                         component->GetType()->GetName().ToString(),
                         component->isEnabled,
                         wrapper.GetAppearanceName().ToString(),
                         wrapper.GetChunkMask());
            }
            else
            {
                LogDebug("[{}] [index={} component={} type={} enabled={}]",
                         ExtensionName,
                         index,
                         component->name.ToString(),
                         component->GetType()->GetName().ToString(),
                         component->isEnabled);
            }

            ++index;
        }
    }
#endif
}

void App::GarmentExtension::ApplyOffsetOverrides(Core::SharedPtr<App::EntityState>& aEntityState,
                                                      Red::DynArray<int32_t>& aOffsets,
                                                      Red::DynArray<Red::ResourcePath>& aResourcePaths)
{
    if (aOffsets.Size() != aResourcePaths.Size())
    {
        aOffsets.Reserve(aResourcePaths.Size());
    }

    if (s_garmentOffsetsEnabled)
    {
        aEntityState->ApplyOffsetOverrides(aResourcePaths, aOffsets);
    }
    else
    {
        aOffsets.Clear();
    }
}

void App::GarmentExtension::EnableGarmentOffsets()
{
    s_garmentOffsetsEnabled = true;
}

void App::GarmentExtension::DisableGarmentOffsets()
{
    s_garmentOffsetsEnabled = false;
}

void App::GarmentExtension::UpdateDynamicAttributes(Core::SharedPtr<EntityState>& aEntityState)
{
    aEntityState->UpdateDynamicAttributes();
}

void App::GarmentExtension::UpdateDynamicAttributes(Core::SharedPtr<EntityState>& aEntityState,
                                                         Red::TweakDBID aEquippedItemID)
{
    aEntityState->UpdateDynamicAttributes(aEquippedItemID);
}

void App::GarmentExtension::UpdateDynamicAttributes()
{
    s_stateManager->UpdateDynamicAttributes();
}

bool App::GarmentExtension::IsUniqueAppearanceName(Red::CName aName)
{
    return aName && aName != DefaultAppearanceName && aName != RandomAppearanceName && aName != EmptyAppearanceName;
}

void App::GarmentExtension::PatchHeadGarmentOverrides(Core::SharedPtr<EntityState>& aEntityState,
                                                           Red::Handle<Red::AppearanceDefinition>& aDefinition)
{
    if (aDefinition->name != AggregatedHeadAppearanceName)
        return;

    for (const auto& part : aDefinition->partsValues)
    {
        for (const auto& componentName : aEntityState->GetPartComponentNames(part.resource.path))
        {
            bool hasComponentOverride = false;

            for (auto& partOverride : aDefinition->partsOverrides)
            {
                if (partOverride.partResource.path
                    && partOverride.partResource.path != part.resource.path
                    && partOverride.partResource.path != DummyAppearancePartPath)
                    continue;

                for (auto& componentOverride : partOverride.componentsOverrides)
                {
                    if (componentOverride.componentName == componentName)
                    {
                        hasComponentOverride = true;
                        break;
                    }
                }

                if (hasComponentOverride)
                {
                    break;
                }
            }

            if (!hasComponentOverride)
            {
                Red::appearancePartComponentOverrides componentOverride;
                componentOverride.componentName = componentName;
                componentOverride.meshAppearance = DefaultAppearanceName;
                componentOverride.chunkMask = std::numeric_limits<uint64_t>::max();
                componentOverride.acceptDismemberment = true;

                Red::appearanceAppearancePartOverrides partOverride;
                partOverride.partResource = DummyAppearancePartPath;
                partOverride.componentsOverrides.PushBack(std::move(componentOverride));

                aDefinition->partsOverrides.PushBack(std::move(partOverride));
            }
        }
    }
}

Core::SharedPtr<App::DynamicAppearanceController>& App::GarmentExtension::GetDynamicAppearanceController()
{
    return s_dynamicAppearance;
}

Core::SharedPtr<App::OverrideTagManager>& App::GarmentExtension::GetTagManager()
{
    return s_tagManager;
}
