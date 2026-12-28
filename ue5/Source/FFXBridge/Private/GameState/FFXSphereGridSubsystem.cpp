#include "GameState/FFXSphereGridSubsystem.h"

#include "Channels/FFXChannelSubsystem.h"
#include "GameState/FFXFilledIn.h"
#include "GameState/FFXSameGame.h"
#include "GameState/FFXSphereGridRecords.h"
#include "GameState/FFXStateText.h"
#include "GameState/FFXStateView.h"
#include "GameState/FFXTableReader.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXSphereGridRecords)
#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXSphereGridSubsystem)
#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXSphereGridTypes)

namespace
{
    TArray<int32> CharactersIn(int32 Bits)
    {
        TArray<int32> Characters;
        for (int32 Character = 0; Bits >> Character != 0; ++Character)
        {
            if (Bits >> Character & 1) Characters.Add(Character);
        }
        return Characters;
    }
}

class FFFXSphereGridState
{
public:
    FFFXSphereGridState(UFFXChannelSubsystem& Channels, const UFFXSessionSubsystem& InSession, const UFFXTableReader& InTables) : Session(InSession), Tables(InTables)
    {
        Now.Open(TEXT("sphere grid"), Channels.ReceiveState<FFFXSphereGridRecord>(TEXT("ffx.sphere-grid")), [](const FFFXSphereGridRecord& Sent) { return Sent; });
        Nodes.Open(TEXT("sphere grid's nodes"), Channels.ReceiveState<FFFXSphereNodesRecord>(TEXT("ffx.sphere-grid.nodes")), [](const FFFXSphereNodesRecord& Sent) { return Sent; });
        Layout.Open(TEXT("sphere grid's layout"), Channels.ReceiveState<FFFXSphereGridLayoutRecord>(TEXT("ffx.sphere-grid.layout")), [](const FFFXSphereGridLayoutRecord& Sent) { return Sent; });
    }

    const TArray<FFFXSphereNode>& GetNodes() const
    {
        return Described.Get(Nodes.GetRevision() + Layout.GetRevision() + Tables.SphereNodeKinds.GetRevision() + Tables.Commands.GetRevision(), [this]
        {
            const TArray<FFFXSphereNodePlace>& Places = Layout.Get().Nodes;
            TArray<FFFXSphereNode> All;
            for (const FFFXSphereNodeRecord& Record : Nodes.Get().Nodes)
            {
                const FFFXSphereNodePlace& Place = Places[All.Num()];
                All.Add({ DescribeKind(Record.Kind), FVector2D(Place.X, Place.Y), CharactersIn(Record.ActivatedBy) });
            }
            return All;
        });
    }

    // Bot: The subsystems the collection keeps for as long as this one.
    const UFFXSessionSubsystem& Session;
    const UFFXTableReader& Tables;

    TFFXStateView<FFFXSphereGridRecord, FFFXSphereGridRecord> Now;
    TFFXStateView<FFFXSphereNodesRecord, FFFXSphereNodesRecord> Nodes;
    TFFXStateView<FFFXSphereGridLayoutRecord, FFFXSphereGridLayoutRecord> Layout;

    // Bot: What the events have told of.
    FFFXSameGame SameGame;
    bool bToldOpen = false;
    TArray<FFFXSphereNodeRecord> ToldNodes;
    uint32 ToldNodesRevision = 0;

private:
    FFFXSphereNodeKind DescribeKind(int32 Id) const
    {
        const FFFXSphereNodeKindRow Row = Tables.SphereNodeKinds.Describe(Id);
        const bool bTeaches = Row.CommandId != 0;
        return { Row.Id, Row.Name, Row.Description, Row.Amount, Row.Stats, bTeaches, bTeaches ? Tables.Commands.Describe(Row.CommandId) : FFFXCommand() };
    }

    TFFXFilledIn<TArray<FFFXSphereNode>> Described;
};

void UFFXSphereGridSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    State = MakePimpl<FFFXSphereGridState>(*Collection.InitializeDependency<UFFXChannelSubsystem>(),
        *Collection.InitializeDependency<UFFXSessionSubsystem>(), *Collection.InitializeDependency<UFFXTableReader>());
}

bool UFFXSphereGridSubsystem::IsOpen() const { return State->Now.Get().bOpen; }
EFFXSphereGrid UFFXSphereGridSubsystem::GetGrid() const { return State->Now.Get().Grid; }
const TArray<FFFXSphereNode>& UFFXSphereGridSubsystem::GetNodes() const { return State->GetNodes(); }
const TArray<FFFXSphereNodeLink>& UFFXSphereGridSubsystem::GetLinks() const { return State->Layout.Get().Links; }

bool UFFXSphereGridSubsystem::GetCurrentNode(int32 CharacterId, int32& NodeId) const
{
    const TArray<int32>& CurrentNodes = State->Now.Get().CurrentNodes;
    if (!CurrentNodes.IsValidIndex(CharacterId)) return false;
    NodeId = CurrentNodes[CharacterId];
    return true;
}

void UFFXSphereGridSubsystem::RaiseEvents()
{
    // Bot: A game that starts is the session's to tell of, alone.
    const bool bSameGame = State->SameGame.Follow(State->Session);
    RaiseOpen(bSameGame);
    RaiseActivated(bSameGame);
}

void UFFXSphereGridSubsystem::RaiseOpen(bool bSameGame)
{
    const bool bOpen = IsOpen();
    const bool bChanged = bOpen != State->bToldOpen;
    State->bToldOpen = bOpen;
    if (bChanged && bSameGame) (bOpen ? OnOpened : OnClosed).Broadcast();
}

void UFFXSphereGridSubsystem::RaiseActivated(bool bSameGame)
{
    const uint32 Revision = State->Nodes.GetRevision();
    if (Revision == State->ToldNodesRevision) return;

    const TArray<FFFXSphereNodeRecord> Before = MoveTemp(State->ToldNodes);
    const TArray<FFFXSphereNodeRecord> Now = State->Nodes.Get().Nodes;
    State->ToldNodes = Now;
    State->ToldNodesRevision = Revision;
    if (!bSameGame || Before.Num() != Now.Num()) return;

    for (int32 Node = 0; Node < Now.Num(); ++Node)
    {
        for (const int32 Character : CharactersIn(Now[Node].ActivatedBy & ~Before[Node].ActivatedBy))
        {
            OnNodeActivated.Broadcast(Node, GetNodes()[Node], State->Tables.Characters.Describe(Character));
        }
    }
}

FString UFFXSphereGridSubsystem::Describe() const
{
    TArray<FString> Lines = { FFXStateText::Of(State->Now.Get()), FString::Printf(TEXT("%d nodes, %d links"), GetNodes().Num(), GetLinks().Num()) };
    const TArray<int32>& CurrentNodes = State->Now.Get().CurrentNodes;
    for (int32 Character = 0; Character < CurrentNodes.Num(); ++Character)
    {
        int32 Activated = 0;
        for (const FFFXSphereNodeRecord& Node : State->Nodes.Get().Nodes) Activated += Node.ActivatedBy >> Character & 1;
        const FString Place = GetNodes().IsValidIndex(CurrentNodes[Character]) ? FFXStateText::Of(GetNodes()[CurrentNodes[Character]]) : TEXT("nowhere");
        Lines.Add(FString::Printf(TEXT("%s: %d activated, stands on %d %s"), *State->Tables.Characters.Describe(Character).Name, Activated, CurrentNodes[Character], *Place));
    }
    return FString::Join(Lines, TEXT("\n"));
}
