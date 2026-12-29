#include "GameState/FFXLevelSubsystem.h"

#include "Channels/FFXChannelSubsystem.h"
#include "Effects/FFXEffectRegistry.h"
#include "Engine/Engine.h"
#include "GameState/FFXActor.h"
#include "GameState/FFXActorSubsystem.h"
#include "GameState/FFXLevelEffect.h"
#include "GameState/FFXGroundSearch.h"
#include "GameState/FFXLevelEffects.h"
#include "GameState/FFXLevelRecords.h"
#include "GameState/FFXSessionSubsystem.h"
#include "GameState/FFXStateText.h"
#include "GameState/FFXStateView.h"
#include "Levels/FFXMapName.h"
#include "Levels/FFXRoomLevelDiscovery.h"
#include "Levels/FFXRoomRoles.h"
#include "Replacement/FFXReplacementSubsystem.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXLevelSubsystem)
#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXLevelTypes)

class FFFXLevelViews
{
public:
    explicit FFFXLevelViews(UFFXChannelSubsystem& Channels)
    {
        Level.Open(TEXT("level"), Channels.ReceiveState<FFFXLevelRecord>(TEXT("ffx.level")), [](const FFFXLevelRecord& Sent) { return Sent; });
        Ground.Open(TEXT("ground"), Channels.ReceiveState<FFFXGroundRecord>(TEXT("ffx.level.ground")), &FFXLevelRecords::ToGround);
        Lighting.Open(TEXT("lighting"), Channels.ReceiveState<FFFXLightingRecord>(TEXT("ffx.level.lighting")), &FFXLevelRecords::ToLighting);
        Wind.Open(TEXT("wind"), Channels.ReceiveState<FFFXWindRecord>(TEXT("ffx.level.wind")), &FFXLevelRecords::ToWind);
    }

    TFFXStateView<FFFXLevelRecord, FFFXLevelRecord> Level;
    TFFXStateView<FFFXGroundRecord, FFFXLevelGround> Ground;
    TFFXStateView<FFFXLightingRecord, FFFXLevelLighting> Lighting;
    TFFXStateView<FFFXWindRecord, FFFXWindState> Wind;
};

void UFFXLevelSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    Session = Collection.InitializeDependency<UFFXSessionSubsystem>();
    UFFXChannelSubsystem& Channels = *Collection.InitializeDependency<UFFXChannelSubsystem>();
    Views = MakePimpl<FFFXLevelViews>(Channels);
    Actors = Collection.InitializeDependency<UFFXActorSubsystem>();
    Effects = MakePimpl<FFFXLevelEffects>(Channels, *this);

    EffectRegistry = Collection.InitializeDependency<UFFXEffectRegistry>();
}

void UFFXLevelSubsystem::AddReferencedObjects(UObject* InThis, FReferenceCollector& Collector)
{
    Super::AddReferencedObjects(InThis, Collector);
    if (UFFXLevelSubsystem* This = CastChecked<UFFXLevelSubsystem>(InThis); This->Effects) This->Effects->AddReferencedObjects(Collector);
}

const FString& UFFXLevelSubsystem::GetLevelName() const { return Views->Level.Get().Name; }
const FString& UFFXLevelSubsystem::GetNextLevelName() const { return Views->Level.Get().NextName; }
const FFFXLevelGround& UFFXLevelSubsystem::GetGround() const { return Views->Ground.Get(); }
const FFFXLevelLighting& UFFXLevelSubsystem::GetLighting() const { return Views->Lighting.Get(); }
const FFFXWindState& UFFXLevelSubsystem::GetWind() const { return Views->Wind.Get(); }
uint32 UFFXLevelSubsystem::GetLightingRevision() const { return Views->Lighting.GetRevision(); }
uint32 UFFXLevelSubsystem::GetGroundRevision() const { return Views->Ground.GetRevision(); }

bool UFFXLevelSubsystem::TryGetGroundAt(const FVector& Location, FFFXGroundPoint& Ground) const
{
    return FFXGroundSearch::TryFindBelow(GetGround(), Location, Ground);
}

TArray<UFFXLevelEffect*> UFFXLevelSubsystem::GetEffects() const { return Effects->Get(); }
UFFXActor* UFFXLevelSubsystem::GetActorInSlot(int32 Slot) const { return Actors->GetActorInSlot(Slot); }

UFFXLevelEffect* UFFXLevelSubsystem::GetEffectOf(const AActor* StandIn) const
{
    const FFFXEffectState* Bound = EffectRegistry->GetBoundState(StandIn);
    return Bound ? Bound->Context.LevelEffect : nullptr;
}

TArray<AActor*> UFFXLevelSubsystem::FindEffectStandIns(const UFFXLevelEffect& Effect, TOptional<EFFXStandInRole> Role) const
{
    return EffectRegistry->GetStandIns(EffectRegistry->FindLevelEffect(Effect), Role);
}

bool UFFXLevelSubsystem::IsEffectReplaced(const UFFXLevelEffect& Effect) const
{
    return UFFXReplacementSubsystem::Get().GetLevelEffectRules().At({ Effect.GetLevelName(), Effect.GetEntry() })
        .ContainsByPredicate([](const FFFXEffectRule& Rule) { return Rule.bHides; });
}

bool UFFXLevelSubsystem::IsPartReplaced(EFFXRoomPart Part) const
{
    return GetReplacedParts().Contains(Part);
}

const TSet<EFFXRoomPart>& UFFXLevelSubsystem::GetReplacedParts() const
{
    if (GetLevelName() == ReplacedPartsLevel) return ReplacedParts;

    ReplacedPartsLevel = GetLevelName();
    ReplacedParts.Reset();
    FString Area, Folder;
    if (FFXMapName::ParseAreaAndFolder(ReplacedPartsLevel, Area, Folder)) ReplacedParts = FFXRoomRoles::KeptParts(FFXRoomLevelDiscovery::Find(TEXT("_") + Folder));
    return ReplacedParts;
}

void UFFXLevelSubsystem::RaiseEvents()
{
    const FTold Before = Told;
    const FTold Now = { GetLevelName(), GetNextLevelName(), Session->GetGamesStarted(), GetLightingRevision(), Views->Wind.GetRevision() };
    Told = Now;

    // Bot: A game that starts is the session's to tell of, alone.
    if (Now.GamesStarted != Before.GamesStarted || Session->IsGameStarting()) return;

    if (Now.Name != Before.Name) OnLoaded.Broadcast(Now.Name);
    if (Now.NextName != Before.NextName && !Now.NextName.IsEmpty()) OnLoading.Broadcast(Now.NextName);
    if (Now.LightingRevision != Before.LightingRevision && OnLightingChanged.IsBound()) OnLightingChanged.Broadcast(GetLighting());
    if (Now.WindRevision != Before.WindRevision && OnWindChanged.IsBound()) OnWindChanged.Broadcast(GetWind());
}

FString UFFXLevelSubsystem::Describe() const
{
    TArray<FString> Lines = { FFXStateText::Of(Views->Level.Get()), TEXT("lighting ") + FFXStateText::Of(GetLighting()), TEXT("wind ") + FFXStateText::Of(GetWind()) };
    Lines.Add(FString::Printf(TEXT("ground of %d triangles, %s"), GetGround().Triangles.Num(), GetGround().bShaded ? TEXT("shaded") : TEXT("unshaded")));
    for (const EFFXRoomPart Part : GetReplacedParts()) Lines.Add(TEXT("replaced: ") + StaticEnum<EFFXRoomPart>()->GetNameStringByValue(static_cast<int64>(Part)));
    for (const UFFXLevelEffect* Effect : GetEffects())
    {
        if (Effect->GetRunState() != EFFXLevelEffectRunState::Running) continue;
        FTransform Transform;
        int32 Bone = INDEX_NONE;
        FString Line = FString::Printf(TEXT("effect %d runs at %s"), Effect->GetEntry(), Effect->TryGetTransform(Transform) ? *Transform.GetLocation().ToCompactString() : TEXT("no place yet"));
        if (Effect->TryGetBoundBone(Bone)) Line += FString::Printf(TEXT(", on bone %d of actor %d"), Bone, Effect->GetBoundActor()->GetSlot());
        if (Effect->IsReplaced()) Line += TEXT(", replaced");
        for (const AActor* StandIn : Effect->GetStandIns()) Line += TEXT(", ") + StandIn->GetName();
        Lines.Add(Line);
    }
    return FString::Join(Lines, TEXT("\n"));
}
