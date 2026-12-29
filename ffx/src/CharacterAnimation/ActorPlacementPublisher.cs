using System;

using Fahrenheit;

namespace FfxUe5;

// Bot: Sends every slot of FFX's actor array to UE5 once per game update.
internal sealed class ActorPlacementPublisher
{
    private readonly StateSender<ActorPlacements> _channel = Ue5Channels.SendState<ActorPlacements>("ffx.actors");
    private readonly ActorModelLooks _looks;
    private readonly ActorClothRuns _cloth;

    private (nint Base, int Count, int Number) _actorArray;
    private ActorPlacement[] _placements = [];
    private nint[] _models = [];

    public ActorPlacementPublisher(FhLogger logger)
    {
        _looks = new ActorModelLooks(logger);
        _cloth = new ActorClothRuns(logger);
    }

    public void Install(FhModule owner)
    {
        _looks.Install(owner);
        _cloth.Install(owner);
    }

    // Bot: Game thread, once the update has ended.
    public void Publish()
    {
        FollowActorArray();
        for (int slot = 0; slot < _placements.Length; slot++)
        {
            ForgetReplacedModel(slot);
            _placements[slot] = ActorPlacementReader.Read(slot, _looks, _cloth);
        }
        _channel.Set(new ActorPlacements(_actorArray.Number, _placements));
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
        (nint Base, int Count, int Number) actorArray = ActorArray.Allocation;
        if (actorArray == _actorArray) return;

        _actorArray = actorArray;
        foreach (nint model in _models) _looks.Forget(model);
        _models     = new nint[actorArray.Count];
        _placements = new ActorPlacement[actorArray.Count];
    }
}
