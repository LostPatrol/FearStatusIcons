// Author a replicated fear affliction and an authority-only mission Blueprint.
#include "FearAuthor.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetRegistry/AssetRegistryState.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "Blueprint/AIBlueprintHelperLibrary.h"
#include "Engine/Blueprint.h"
#include "HAL/FileManager.h"
#include "K2Node_AssignmentStatement.h"
#include "K2Node_CallFunction.h"
#include "K2Node_CustomEvent.h"
#include "K2Node_DynamicCast.h"
#include "K2Node_Event.h"
#include "K2Node_IfThenElse.h"
#include "K2Node_MacroInstance.h"
#include "K2Node_Self.h"
#include "K2Node_TemporaryVariable.h"
#include "K2Node_VariableGet.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetStringLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"
#include "Modules/ModuleManager.h"

IMPLEMENT_PRIMARY_GAME_MODULE(FDefaultGameModuleImpl, FSD, "FSD");

namespace
{
// DRG loads InitCave when entering a mission.
constexpr TCHAR InitPackage[] = TEXT("/Game/FearStatusIcons/InitCave");
// Share one affliction asset identity between the authority and the display peers.
constexpr TCHAR AfflictionPackage[] = TEXT("/Game/FearStatusIcons/PAF_FearStatusIcons");
// The native Fear weapon upgrade category uses this texture in Season 07.
constexpr TCHAR IconPackage[] = TEXT("/Game/UI/Art/Icons/Icons_Upgrades/Updated_Icons/Icon_Upgrade_Fear");
// A second hit can kill a fleeing enemy between 100 ms samples. Check at 30 Hz.
constexpr TCHAR SampleSeconds[] = TEXT("0.033333");
// The stock flee task reads this key to enter and clears it on recovery or abort.
constexpr TCHAR FleeKey[] = TEXT("IsFleeing");
// Suppress the icon for these exact stock classes regardless of the fear source.
constexpr const TCHAR* ExcludedClasses[] = {
    TEXT("/Game/Critters/Prospector/ENE_Prospector.ENE_Prospector_C"),
    TEXT("/Game/Enemies/Jelly_Breeder/ENE_JellyBreeder_Normal.ENE_JellyBreeder_Normal_C"),
    TEXT("/Game/Enemies/Plague/PlagueBreeder/ENE_JellyBreeder_RockpoxPlague.ENE_JellyBreeder_RockpoxPlague_C"),
    TEXT("/Game/Enemies/Woodlouse/ENE_Woodlouse.ENE_Woodlouse_C"),
    TEXT("/Game/Enemies/Woodlouse/ENE_Woodlouse_Youngling.ENE_Woodlouse_Youngling_C"),
    TEXT("/Game/Enemies/InfestationLarva/ENE_InfestationLarva.ENE_InfestationLarva_C"),
    TEXT("/Game/Enemies/Plague/PlagueLarva/ENE_PlagueLarva.ENE_PlagueLarva_C"),
    TEXT("/Game/Enemies/Spider/TankBoss/BossTwins/ENE_Spider_Boss_TwinA.ENE_Spider_Boss_TwinA_C"),
    TEXT("/Game/Enemies/Spider/TankBoss/BossTwins/ENE_Spider_Boss_TwinB.ENE_Spider_Boss_TwinB_C"),
    TEXT("/Game/Enemies/Spider/TankBoss/BossHeavy/ENE_Spider_Boss_Heavy.ENE_Spider_Boss_Heavy_C"),
    TEXT("/Game/GameElements/GameEvents/CoreRift/BP_CoreRift.BP_CoreRift_C"),
    TEXT("/Game/GameElements/GameEvents/CoreRift/BP_RiftCrystal.BP_RiftCrystal_C"),
    TEXT("/Game/GameElements/Missions/Warnings/CoreCorruption/BP_CoreCorruption_Crystal.BP_CoreCorruption_Crystal_C"),
};
// Use deep purple for the fear icon's inner hexagon.
const FColor FearBackground(107, 61, 145);

#include "FearGraph.inl"

// Save an owned asset or an editor-only stand-in at its expected asset path.
void Save(UObject* Asset)
{
    FAssetRegistryModule::AssetCreated(Asset);
    auto* Package = Asset->GetOutermost();
    Package->MarkPackageDirty();
    check(UPackage::SavePackage(Package, Asset, RF_Public | RF_Standalone,
        *FPackageName::LongPackageNameToFilename(Package->GetName(), FPackageName::GetAssetPackageExtension())));
}

// Let the stock enemy affliction widget lay out the texture in its own slot.
UPawnAffliction* MakeAffliction()
{
    auto* Texture = NewObject<UTexture2D>(CreatePackage(IconPackage), TEXT("Icon_Upgrade_Fear"), RF_Public | RF_Standalone);
    // Cook a stand-in reference while leaving the game's original texture out of the Pak.
    const uint8 EditorPixel[] = {255, 255, 255, 255};
    Texture->Source.Init(1, 1, 1, 1, TSF_BGRA8, EditorPixel);
    Save(Texture);

    auto* Asset = NewObject<UPawnAffliction>(CreatePackage(AfflictionPackage),
        TEXT("PAF_FearStatusIcons"), RF_Public | RF_Standalone);
    Asset->Icon = Texture;
    Asset->IconColor = FColor::White;
    Asset->IconColorBG = FearBackground;
    Save(Asset);
    return Asset;
}

// Match exact stock class paths without loading enemy assets or excluding their subclasses.
UEdGraphPin* SupportsFearIcon(UEdGraph* Graph, UEdGraphPin* Pawn)
{
    auto* Class = Call(Graph, UGameplayStatics::StaticClass(), TEXT("GetObjectClass"));
    Wire(Pawn, Class, TEXT("Object"));
    auto* SoftClass = Call(Graph, UKismetSystemLibrary::StaticClass(), TEXT("Conv_ClassToSoftClassReference"));
    Wire(Out(Class), SoftClass, TEXT("Class"));
    auto* Path = Call(Graph, UKismetSystemLibrary::StaticClass(), TEXT("Conv_SoftClassReferenceToString"));
    Wire(Out(SoftClass), Path, TEXT("SoftClassReference"));

    UEdGraphPin* Excluded = nullptr;
    for (const TCHAR* ClassPath : ExcludedClasses)
    {
        auto* Match = Call(Graph, UKismetStringLibrary::StaticClass(), TEXT("EqualEqual_StrStr"));
        Wire(Out(Path), Match, TEXT("A"));
        Pin(Match, TEXT("B"))->DefaultValue = ClassPath;
        if (Excluded)
        {
            auto* Either = Call(Graph, UKismetMathLibrary::StaticClass(), TEXT("BooleanOR"));
            Wire(Excluded, Either, TEXT("A"));
            Wire(Out(Match), Either, TEXT("B"));
            Excluded = Out(Either);
        }
        else
        {
            Excluded = Out(Match);
        }
    }
    auto* Allowed = Call(Graph, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"));
    Wire(Excluded, Allowed, TEXT("A"));
    return Out(Allowed);
}

// Mirror only changes into the actor's existing replicated affliction list.
void SyncPawns(UEdGraph* Graph, UEdGraphPin* Exec, UPawnAffliction* Asset)
{
    auto* Loop = GetPawns(Graph, Exec);
    auto* Pawn = Cast(Graph, Pin(Loop, TEXT("Array Element")), AFSDPawn::StaticClass());
    auto* Health = Component(Graph, Pawn, UEnemyHealthComponent::StaticClass());
    auto* HasHealth = Branch(Graph, Pin(Loop, TEXT("LoopBody")), Valid(Graph, Health));
    auto* Afflictions = Component(Graph, Pawn, UPawnAfflictionComponent::StaticClass());
    auto* HasAfflictions = Branch(Graph, Then(HasHealth), Valid(Graph, Afflictions));

    auto* Alive = Call(Graph, UHealthComponentBase::StaticClass(), TEXT("IsAlive"), nullptr, Health);
    auto* PawnFleeing = Call(Graph, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"));
    Wire(Out(Alive), PawnFleeing, TEXT("A"));
    Wire(ReadFear(Graph, Pawn), PawnFleeing, TEXT("B"));
    auto* HasFear = Branch(Graph, Then(HasAfflictions), Out(PawnFleeing));

    // The stock flee task requires pathfinder movement. Fixed enemies can still set both fear flags.
    auto* Movement = Component(Graph, Pawn, UDeepPathfinderMovement::StaticClass());
    auto* CanRunFleeTask = Branch(Graph, Then(HasFear), Valid(Graph, Movement));
    auto* Blackboard = Call(Graph, UAIBlueprintHelperLibrary::StaticClass(), TEXT("GetBlackboard"));
    Wire(Pawn, Blackboard, TEXT("Target"));
    auto* HasBlackboard = Branch(Graph, Then(CanRunFleeTask), Valid(Graph, Out(Blackboard)));
    auto* AIFleeing = Call(Graph, UBlackboardComponent::StaticClass(), TEXT("GetValueAsBool"),
        nullptr, Out(Blackboard));
    auto* Key = Call(Graph, UKismetSystemLibrary::StaticClass(), TEXT("MakeLiteralName"));
    Pin(Key, TEXT("Value"))->DefaultValue = FleeKey;
    Wire(Out(Key), AIFleeing, TEXT("KeyName"));
    auto* Eligible = Branch(Graph, Then(HasBlackboard), Out(AIFleeing));

    // Join the guarded blackboard read and the paths where the icon must be cleared.
    auto* Desired = Node<UK2Node_TemporaryVariable>(Graph);
    Desired->VariableType.PinCategory = UEdGraphSchema_K2::PC_Boolean;
    Desired->AllocateDefaultPins();
    auto* Clear = Assign(Graph, Pin(HasFear, TEXT("else")), Desired->GetVariablePin());
    Wire(Pin(CanRunFleeTask, TEXT("else")), Clear, TEXT("execute"));
    Wire(Pin(HasBlackboard, TEXT("else")), Clear, TEXT("execute"));
    Wire(Pin(Eligible, TEXT("else")), Clear, TEXT("execute"));
    Clear->GetValuePin()->DefaultValue = TEXT("false");
    auto* Read = Assign(Graph, Then(Eligible), Desired->GetVariablePin(), SupportsFearIcon(Graph, Pawn));

    auto* Active = Call(Graph, UPawnAfflictionComponent::StaticClass(), TEXT("IsAfflictedBy"), nullptr, Afflictions);
    Pin(Active, TEXT("Affliction"))->DefaultObject = Asset;
    auto* Different = Call(Graph, UKismetMathLibrary::StaticClass(), TEXT("NotEqual_BoolBool"));
    Wire(Desired->GetVariablePin(), Different, TEXT("A"));
    Wire(Out(Active), Different, TEXT("B"));

    auto* NeedsUpdate = Branch(Graph, Then(Read), Out(Different));
    Wire(Then(Clear), NeedsUpdate, TEXT("execute"));
    auto* Add = Branch(Graph, Then(NeedsUpdate), Desired->GetVariablePin());
    auto* Push = Call(Graph, UPawnAfflictionComponent::StaticClass(), TEXT("PushAffliction"), Then(Add), Afflictions);
    Pin(Push, TEXT("Affliction"))->DefaultObject = Asset;
    Pin(Push, TEXT("Networked"))->DefaultValue = TEXT("true");
    // Send a newly added icon before a quick follow-up hit can remove it.
    Call(Graph, AActor::StaticClass(), TEXT("ForceNetUpdate"), Then(Push), Pawn);
    auto* Pop = Call(Graph, UPawnAfflictionComponent::StaticClass(), TEXT("PopAffliction"),
        Pin(Add, TEXT("else")), Afflictions);
    Pin(Pop, TEXT("Affliction"))->DefaultObject = Asset;
}

// Start the Blueprint timer only on worlds that own the game's authority.
UBlueprint* MakeInitializer(UPawnAffliction* Asset)
{
    auto* Blueprint = FKismetEditorUtilities::CreateBlueprint(AActor::StaticClass(), CreatePackage(InitPackage),
        TEXT("InitCave"), BPTYPE_Normal, UBlueprint::StaticClass(), UBlueprintGeneratedClass::StaticClass());
    auto* Graph = Blueprint->UbergraphPages[0];
    auto* Begin = Node<UK2Node_Event>(Graph);
    Begin->EventReference.SetExternalMember(TEXT("ReceiveBeginPlay"), AActor::StaticClass());
    Begin->bOverrideFunction = true;
    Begin->AllocateDefaultPins();

    // A locally spawned guest actor can have authority over itself. Only the host has a GameMode.
    auto* GameMode = Call(Graph, UGameplayStatics::StaticClass(), TEXT("GetGameMode"));
    auto* Authority = Branch(Graph, Then(Begin), Valid(Graph, Out(GameMode)));
    auto* Self = Node<UK2Node_Self>(Graph);
    Self->AllocateDefaultPins();
    auto* Timer = Call(Graph, UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), Then(Authority));
    Wire(Pin(Self, TEXT("self")), Timer, TEXT("Object"));
    Pin(Timer, TEXT("FunctionName"))->DefaultValue = TEXT("SyncFearStatuses");
    Pin(Timer, TEXT("Time"))->DefaultValue = SampleSeconds;
    Pin(Timer, TEXT("bLooping"))->DefaultValue = TEXT("true");

    auto* Refresh = Node<UK2Node_CustomEvent>(Graph);
    Refresh->CustomFunctionName = TEXT("SyncFearStatuses");
    Refresh->AllocateDefaultPins();
    SyncPawns(Graph, Then(Refresh), Asset);
    return Blueprint;
}

// Keep the generated assets in MINT's registry and omit the stock icon fixture.
bool FilterRegistry(const FString& Input, const FString& Output)
{
    TUniquePtr<FArchive> Source(IFileManager::Get().CreateFileReader(*Input));
    FAssetRegistryState Registry;
    if (!Source || !Registry.Load(*Source)) return false;
    FAssetRegistrySerializationOptions Options;
    Options.bSerializeAssetRegistry = true;
    Options.bSerializePackageData = true;
    Registry.PruneAssetData({ FName(InitPackage), FName(AfflictionPackage) }, {}, Options);
    if (Registry.GetAssetsByPackageName(FName(InitPackage)).Num() == 0 ||
        Registry.GetAssetsByPackageName(FName(AfflictionPackage)).Num() == 0)
    {
        UE_LOG(LogTemp, Error, TEXT("The cooked registry does not contain both Fear Status Icons packages."));
        return false;
    }
    TUniquePtr<FArchive> Destination(IFileManager::Get().CreateFileWriter(*Output));
    return Destination && Registry.Save(*Destination, Options);
}
}

// Generate the cooked inputs or filter the resulting asset registry.
int32 UFearAuthorCommandlet::Main(const FString& Params)
{
    FString Input;
    FString Output;
    if (FParse::Value(*Params, TEXT("RegistryInput="), Input) && FParse::Value(*Params, TEXT("RegistryOutput="), Output))
    {
        return FilterRegistry(Input, Output) ? 0 : 1;
    }
    auto* Blueprint = MakeInitializer(MakeAffliction());
    FKismetEditorUtilities::CompileBlueprint(Blueprint);
    if (Blueprint->Status == BS_Error) return 1;
    Save(Blueprint);
    UE_LOG(LogTemp, Display, TEXT("FEAR_STATUS_ICONS_GENERATED"));
    return 0;
}
