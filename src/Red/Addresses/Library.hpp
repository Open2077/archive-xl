#pragma once

namespace Red::AddressLib
{
constexpr uint32_t Main = 240386859;

// Cyberpunk 2.51: the three hashes changed, same functions and signatures (2.5: 1523060616, 1255673638, 660606521).
constexpr uint32_t ExtensionService_Bootstrap = 2729382209;
constexpr uint32_t ExtensionService_Shutdown = 2436305119;
constexpr uint32_t ExtensionLoader_Configure = 1778061298;
// Cyberpunk 2.51: new hash, same function and signature (2.5: 1350506587). Declared only, not called.
constexpr uint32_t ExtensionLoader_AddConfig = 3288537620;

// Cyberpunk 2.51 inlined AISpotPersistentDataArray::Reserve (2.5: 3842971216): ArchiveXL calls the
// DynamicBuffer resize it wrapped with the array's move callback.
constexpr uint32_t AISpotPersistentDataArray_MoveItems = 2496338931;
constexpr uint32_t DynamicBuffer_ResizeBuffer = 2057311186; // red::DynamicBuffer::ResizeBuffer
constexpr uint32_t AIWorkspotManager_RegisterSpots = 2515346652;

constexpr uint32_t AnimatedComponent_InitializeAnimations = 2855474741;

constexpr uint32_t AppearanceChanger_ComputePlayerGarment = 3243419919;
constexpr uint32_t AppearanceChanger_GetBaseMeshOffset = 4219677283;
constexpr uint32_t AppearanceChanger_GetSuffixes = 63057648;
constexpr uint32_t AppearanceChanger_GetSuffixValue = 3294244838;
constexpr uint32_t AppearanceChanger_RegisterPart = 3169139695;
constexpr uint32_t AppearanceChanger_SelectAppearanceName = 2770550105;

constexpr uint32_t AppearanceChangeSystem_ChangeAppearance1 = 735526026;
constexpr uint32_t AppearanceChangeSystem_ChangeAppearance2 = 386815609;

constexpr uint32_t AppearanceDefinition_ExtractPartComponents = 39206067;

constexpr uint32_t AppearanceNameVisualTagsPreset_GetVisualTags = 1186798404;

constexpr uint32_t AppearanceResource_PostLoad = 3141736993;
constexpr uint32_t AppearanceResource_FindAppearanceDefinition = 549398675;

constexpr uint32_t AttachmentSlots_InitializeSlots = 3224838039;
// Cyberpunk 2.51 inlined AttachmentSlots::IsSlotEmpty / IsSlotSpawning (2.5: 4231927464, 1283201918) into
// their only callers, the transaction system wrappers below, and UpdateWithExclusiveLock (2.5: 2050568765)
// into its only caller, AttachmentSlots_UpdateLockedCaller.
constexpr uint32_t AttachmentSlots_Update = 1320235495;
constexpr uint32_t AttachmentSlots_UpdateLockedCaller = 56564470;

// Cyberpunk 2.51 inlined the two buffer reader constructors (2.5: 1299073554, 3578095989):
// ArchiveXL rebuilds them from the allocator, the two vtables and the type 1 reader init.
constexpr uint32_t BufferReader_Allocate = 348001027;
constexpr uint32_t BufferReader_VtableType0 = 1993741748;
constexpr uint32_t BufferReader_VtableType1 = 1574769982;
constexpr uint32_t BufferReader_InitType1 = 1045964686;

constexpr uint32_t CNamePool_RegisterName = 627643257;
// Cyberpunk 2.51 (2.5: 2878476560): now takes the pool as `this`:
// StringView* (CNamePool* aPool, StringView* aOut, CName aName). Declared only, not used by ArchiveXL.
constexpr uint32_t CNamePool_GetStringView = 1601705060;

constexpr uint32_t CBaseEngine_InitEngine = 3273923080;
constexpr uint32_t CBaseEngine_LoadGatheredResources = 3729789488;

// Cyberpunk 2.51 inlined FeetController::CheckState (2.5: 3015323410) into its only caller
// (FeetController_UpdateState), which then hands each state to the controllers' shared ApplyState virtual.
constexpr uint32_t CharacterCustomizationFeetController_UpdateState = 2438273506;
constexpr uint32_t CharacterCustomizationController_ApplyState = 194529111;

constexpr uint32_t CharacterCustomizationGenitalsController_OnAttach = 1782982010;
constexpr uint32_t CharacterCustomizationGenitalsController_CheckState = 2347184335;

constexpr uint32_t CharacterCustomizationHairstyleController_OnDetach = 2249860539;
constexpr uint32_t CharacterCustomizationHairstyleController_CheckState = 2652844338;

constexpr uint32_t CharacterCustomizationHelper_GetHairColor = 3414699684;

constexpr uint32_t CharacterCustomizationState_FinalizePart = 716262863;
constexpr uint32_t CharacterCustomizationState_GetHeadAppearances1 = 4051123539;
constexpr uint32_t CharacterCustomizationState_GetHeadAppearances2 = 3766105236;
constexpr uint32_t CharacterCustomizationState_GetBodyAppearances1 = 4014159024;
constexpr uint32_t CharacterCustomizationState_GetBodyAppearances2 = 56573295;
constexpr uint32_t CharacterCustomizationState_GetArmsAppearances1 = 110771572;
constexpr uint32_t CharacterCustomizationState_GetArmsAppearances2 = 4059182261;

constexpr uint32_t CharacterCustomizationSystem_Initialize = 2343126786;
constexpr uint32_t CharacterCustomizationSystem_Uninitialize = 402202441;
constexpr uint32_t CharacterCustomizationSystem_GetResource = 4275058446;
constexpr uint32_t CharacterCustomizationSystem_EnsureState = 787099588;
constexpr uint32_t CharacterCustomizationSystem_InitializeAppOption = 1092645213;
constexpr uint32_t CharacterCustomizationSystem_InitializeMorphOption = 3776734053;
constexpr uint32_t CharacterCustomizationSystem_InitializeSwitcherOption = 2229107513;
constexpr uint32_t CharacterCustomizationSystem_InitializeOptionsFromState = 1168449474;

constexpr uint32_t CMesh_PostLoad = 2272530537;
// Cyberpunk 2.51 inlined CMesh::GetAppearance (2.5: 773462733): FindAppearance, then FindAppearance
// with the default appearance name global.
constexpr uint32_t CMesh_FindAppearance = 3007126651;
constexpr uint32_t CMesh_DefaultAppearanceName = 1486754928;
constexpr uint32_t CMesh_LoadMaterialsAsync = 479081020;
constexpr uint32_t CMesh_AddStubAppearance = 555290091;
constexpr uint32_t CMesh_ShouldPreloadAppearances = 503977943;

constexpr uint32_t MeshMaterialBuffer_LoadMaterialAsync = 1609519068;

constexpr uint32_t Entity_Attach = 4248638169;
constexpr uint32_t Entity_Detach = 2263681375;
constexpr uint32_t Entity_Dispose = 2515274237;
constexpr uint32_t Entity_Initialize = 3490519617;
constexpr uint32_t Entity_Assemble = 2182550867;
constexpr uint32_t Entity_Reassemble = 1560690857;
constexpr uint32_t Entity_Uninitialize = 3596356635;
// Entity_RequestComponents (2.5: 2296260874) was declared but never called; inlined in 2.51, removed.

constexpr uint32_t EntityBuilder_ExtractComponentsJob = 489494088;
// Cyberpunk 2.51 inlined ScheduleExtractComponentsJob (2.5: 437791594) into its only caller,
// which keeps the 2.5 signature (WeakPtr<EntityBuilder>&, JobQueue&).
constexpr uint32_t EntityBuilder_ScheduleExtractComponents = 286399256;

constexpr uint32_t EntitySpawner_SpawnFromTemplate = 2509382878;

constexpr uint32_t EntityTemplate_OnLoad = 2741376473;
constexpr uint32_t EntityTemplate_FindAppearance = 36838056;

constexpr uint32_t FactoryIndex_LoadFactoryAsync = 1931943018;
// Cyberpunk 2.51 inlined FactoryIndex::ResolveResource (2.5: 3040549301): find the entry, read its path.
constexpr uint32_t FactoryIndex_FindEntry = 3139705165;

constexpr uint32_t GameApplication_InitResourceDepot = 2923109755;

constexpr uint32_t GarmentAssembler_FindState = 2594581880;
// Cyberpunk 2.51 inlined RemoveItem (2.5: 1863723270) and ProcessGarment (2.5: 29053464) into their callers.
// ProcessGarment's body is the job builder below (2.5 ProcessGarment with the job group inserted).
constexpr uint32_t GarmentAssembler_ProcessGarmentJob = 3456328523;
// Cyberpunk 2.51 (2.5: 809178766): the params struct is split into (context*, template by value, unk*, JobGroup&).
constexpr uint32_t GarmentAssembler_ExtractComponentsJob = 3273676055;
constexpr uint32_t GarmentAssembler_ExtractComponentsJobRunner = 2113283395;
constexpr uint32_t GarmentAssembler_ProcessSkinnedMesh = 1663588463;
constexpr uint32_t GarmentAssembler_ProcessMorphedMesh = 1567972572;
constexpr uint32_t GarmentAssembler_OnGameDetach = 709304039;

// Cyberpunk 2.51 inlined the four GarmentAssemblerState requests (2.5: AddItem 2294423397, AddCustomItem
// 3128897273, ChangeItem 3740082313, ChangeCustomItem 956641309) and RemoveItem into the callers below.
// ArchiveXL hooks the state primitives they share and tells the paths apart by call site.
constexpr uint32_t GarmentAssemblerState_InsertItem = 1925458827;     // (state, app*, hash, offset, a5)
constexpr uint32_t GarmentAssemblerState_EraseItem = 3996719784;      // (state, hash, offset)
constexpr uint32_t GarmentAssemblerState_ApplyOverrides = 3171300420; // (state, overrides*, hash, a5)
constexpr uint32_t GarmentAssembler_AddItems = 932916046;             // AddItem + AddCustomItem
constexpr uint32_t GarmentAssembler_ChangeItems = 1570255298;         // ChangeItem + ChangeCustomItem
constexpr uint32_t GarmentAssembler_RemoveItems1 = 1483741427;        // RemoveItem
constexpr uint32_t GarmentAssembler_RemoveItems2 = 2352356675;        // RemoveItem (+ ProcessGarment)
constexpr uint32_t GarmentAssembler_ProcessGarment1 = 1912220693;
constexpr uint32_t GarmentAssembler_ProcessGarment2 = 3236895362;
constexpr uint32_t GarmentAssembler_ProcessGarment3 = 2879529144;

constexpr uint32_t ImpostorComponent_OnAttach = 4002093843;

constexpr uint32_t InkSpawner_FinishAsyncSpawn = 4097515464;
constexpr uint32_t InkSpawner_ControllerInjectionEnabled = 2890273101;

constexpr uint32_t InkWidgetLibrary_AsyncSpawnFromExternal = 225197914;
constexpr uint32_t InkWidgetLibrary_AsyncSpawnFromLocal = 2342073570;
constexpr uint32_t InkWidgetLibrary_SpawnFromExternal = 506278179;
constexpr uint32_t InkWidgetLibrary_SpawnFromLocal = 1158555307;

constexpr uint32_t InkWorldLayer_UpdateComponents = 2254060789;

constexpr uint32_t ItemFactoryAppearanceChangeRequest_LoadTemplate = 1291460507;
constexpr uint32_t ItemFactoryAppearanceChangeRequest_LoadAppearance = 3392610574;

constexpr uint32_t ItemFactoryRequest_LoadAppearance = 3659799256;

constexpr uint32_t IPlacedComponent_SetTransform = 1828854026;

// Cyberpunk 2.51 inlined JobHandle::Wait (2.5: 1576079097): the dispatcher wait it called.
constexpr uint32_t JobDispatcher_Wait = 1883184116;
constexpr uint32_t JobDispatcher_Instance = 1508445968;

constexpr uint32_t JournalManager_LoadJournal = 1964512489;
constexpr uint32_t JournalManager_TrackQuest = 3274382593;

constexpr uint32_t JournalRootFolderEntry_Initialize = 1945256833;

constexpr uint32_t JournalTree_ProcessJournalIndex = 2052144225;

constexpr uint32_t Localization_LoadOnScreens = 3550098299;
constexpr uint32_t Localization_LoadSubtitles = 772484645;
constexpr uint32_t Localization_LoadVoiceOvers = 4223669659;
constexpr uint32_t Localization_LoadLipsyncs = 1488657506;

constexpr uint32_t LootResourceData_Read = 647500563;

constexpr uint32_t MappinSystem_GetMappinData = 3603701972;
constexpr uint32_t MappinSystem_GetPoiData = 2918455690;
constexpr uint32_t MappinSystem_OnStreamingWorldLoaded = 140387944;

constexpr uint32_t MeshAppearance_LoadMaterialSetupAsync = 1419388740;

constexpr uint32_t MorphTargetMesh_PostLoad = 1523127443;

constexpr uint32_t MorphTargetManager_ApplyMorphTarget = 633871992;

constexpr uint32_t PersistencySystem_SetPersistentStateData = 546121377;

constexpr uint32_t QuestLoader_ProcessPhaseResource = 790570700;

constexpr uint32_t QuestsSystem_OnGameRestored = 2048921710;

constexpr uint32_t QuestRootInstance_Start = 797843833;

constexpr uint32_t ResourceDepot_InitializeArchives = 2892763485;
constexpr uint32_t ResourceDepot_LoadArchives = 3573367139;
constexpr uint32_t ResourceDepot_RequestResource = 2450934495;
constexpr uint32_t ResourceDepot_CheckResource = 43194193;

constexpr uint32_t ResourceLoader_RequestResource = 2365013187; // res::ResourceLoader::IssueLoadingRequest
// Cyberpunk 2.51 inlined ResourceLoader::OnUpdate (2.5: 3955625134) into the engine tick: the update it
// called, now reached only when the loader is set.
constexpr uint32_t ResourceLoader_UpdateQueue = 4034073257;

constexpr uint32_t ResourcePath_Create = 3998356057;

constexpr uint32_t ResourceSerializer_Load = 2577814646;
constexpr uint32_t ResourceSerializer_Deserialize = 2901686778;
constexpr uint32_t ResourceSerializer_PostLoad = 1350901460;
constexpr uint32_t ResourceSerializer_OnDependenciesReady = 3892979844;
constexpr uint32_t ResourceSerializer_OnResourceReady = 1147149338;

constexpr uint32_t StreamingSector_PostLoad = 3972601611;

constexpr uint32_t StreamingWorld_Serialize = 410718963;

constexpr uint32_t RuntimeSystemWorldStreaming_LoadWorldJob = 2872059340;

constexpr uint32_t TPPRepresentationComponent_OnAttach = 4129169021;
constexpr uint32_t TPPRepresentationComponent_OnItemEquipped = 4010810747;
constexpr uint32_t TPPRepresentationComponent_OnItemUnequipped = 1933319146;
// Cyberpunk 2.51 inlined RegisterAffectedItem (2.5: 3037343626) and IsAffectedSlot (2.5: 678894266) into
// OnAttach / OnItemEquipped / OnItemUnequipped. ArchiveXL rebuilds RegisterAffectedItem from the lock and
// the insert, and reads the affected slot table the inlined check walks.
constexpr uint32_t TPPRepresentationComponent_InsertAffectedItem = 257177356;
constexpr uint32_t TPPRepresentationComponent_AffectedSlotsBegin = 3019250798;
constexpr uint32_t TPPRepresentationComponent_AffectedSlotsEnd = 2237929577;

constexpr uint32_t RecursiveMutex_Lock = 3268414322;

constexpr uint32_t TransactionSystem_GetAttachmentSlots = 4293273607;
constexpr uint32_t TransactionSystem_IsSlotEmpty = 952376013;
constexpr uint32_t TransactionSystem_IsSlotSpawning = 3317243811;

constexpr uint32_t TweakDB_Load = 63182599; // game::data::TweakDB::LoadOptimized
}
