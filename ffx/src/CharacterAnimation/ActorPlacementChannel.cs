using Fahrenheit;

namespace FfxUe5;

// Bot: Publishes every actor's placement once per game update under the mirror's frameId, read by the plugin's
// FFXActorPlacementChannel.h while FFX waits at the frame gate. Each actor array FFX allocates gets its own
// generation, sized to it.
internal sealed class ActorPlacementChannel
{
    public const string AnchorName = "FFX_UE5_ActorPlacement";

    private const uint LayoutVersion = 7;

    private const int OffFrameId    = 0;
    private const int OffActorCount = 4;
    private const int OffSlots      = 16;

    private readonly GenerationalSection _section = new(AnchorName, LayoutVersion);
    private readonly ActorModelLooks _looks;
    private readonly ActorClothRuns _cloth;

    private (nint Base, int Count)? _actorArray;
    private nint[] _models = [];

    public ActorPlacementChannel(FhLogger logger)
    {
        _looks = new ActorModelLooks(logger);
        _cloth = new ActorClothRuns(logger);
    }

    public void Open(FhLogger logger) => _section.Open(logger);

    public void Install(FhModule owner)
    {
        _looks.Install(owner);
        _cloth.Install(owner);
    }

    // Bot: Game thread at PostUpdate, under the frameId this step will present.
    public void Publish(uint frameId)
    {
        if (!_section.IsOpen) return;

        FollowActorArray();

        int actorCount = _actorArray!.Value.Count;
        for (int slot = 0; slot < actorCount; slot++)
        {
            ForgetReplacedModel(slot);
            ActorPlacement placement = ActorPlacementReader.Read(slot, _looks, _cloth);
            _section.WriteStruct(OffSlots + slot * ActorPlacement.Size, ref placement);
        }
        _section.WriteUInt32(OffFrameId, frameId);
        _cloth.NextPublish();
    }

    private void ForgetReplacedModel(int slot)
    {
        nint model = ActorPlacementReader.GraphicInstance(slot);
        if (model == _models[slot]) return;

        _looks.Forget(_models[slot]);
        _models[slot] = model;
    }

    private void FollowActorArray()
    {
        (nint Base, int Count) actorArray = ActorArray.Shape;
        if (actorArray == _actorArray) return;

        _actorArray = actorArray;
        foreach (nint model in _models) _looks.Forget(model);
        _models = new nint[actorArray.Count];

        _section.Replace(OffSlots + actorArray.Count * ActorPlacement.Size);
        _section.WriteUInt32(OffActorCount, (uint)actorArray.Count);
        _section.Publish();
    }
}
