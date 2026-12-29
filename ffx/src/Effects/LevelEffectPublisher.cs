using System.Numerics;

using Fahrenheit;

namespace FfxUe5;

// Bot: Sends UE5 every fp entry of the loaded room after each of FFX's updates.
internal sealed class LevelEffectPublisher
{
    private readonly StateSender<LevelEffectsRecord> _channel = Ue5Channels.SendState<LevelEffectsRecord>("ffx.level.effects");
    private readonly FhLogger _logger;

    private bool _reportedStrayBinding;

    public LevelEffectPublisher(FhLogger logger)
    {
        _logger = logger;
    }

    // Bot: Game thread.
    public void Publish(string level, int entryCount, LevelEffectPlacement placement)
    {
        var entries = new LevelEffectRecord[entryCount];
        for (int entry = 0; entry < entryCount; entry++) entries[entry] = Read(entry, placement);
        _channel.Set(new LevelEffectsRecord(level, entries));
    }

    private LevelEffectRecord Read(int entry, LevelEffectPlacement placement)
    {
        bool hasMatrix = placement.TryGetMatrix(entry, out Matrix4x4 matrix);
        bool onBone = placement.TryGetBone(entry, out Matrix4x4 boneMatrix);
        bool bound = LevelEffectPlacement.TryReadBoundActor(entry, out nint actor, out int bone) && IsInActorArray(actor, entry);
        return new LevelEffectRecord(
            RunState:       LevelEffectPlacement.ReadRunState(entry),
            HasWorldMatrix: hasMatrix,
            WorldMatrix:    RowMatrix.From(hasMatrix ? matrix : Matrix4x4.Identity),
            BoundToSlot:    bound ? ActorArray.SlotOf(actor) : -1,
            BoundBone:      bound ? bone : -1,
            HasBoneMatrix:  bound && onBone,
            BoneMatrix:     RowMatrix.From(bound && onBone ? boneMatrix : Matrix4x4.Identity));
    }

    private bool IsInActorArray(nint actor, int entry)
    {
        if (ActorArray.Holds(actor)) return true;

        if (!_reportedStrayBinding)
        {
            _reportedStrayBinding = true;
            _logger.Error($"[level-effects] fp entry {entry} is bound to actor 0x{actor:X}, outside FFX's actor array; UE5 gets it unbound.");
        }
        return false;
    }
}
