namespace FfxUe5;

// Bot: The channel ffx.actors.animation, which the plugin reads as FFXActorClip.h's structs: what FFX plays on every slot of
// its actor array. Tick counts FFX's updates.
internal readonly record struct ActorAnimations(uint Tick, ActorAnimation[] Actors);

internal readonly record struct ActorAnimation(ActorClip Start, ActorClipShown Shown, ActorBabble Babble);

// Bot: The clip FFX shows, from the update it first decoded it. Version changes each time FFX shows a new one, and is 0 before
// the first. MotionVersion changes each time FFX starts a motion, and not as the motion's script goes on to its next clip or loops.
internal readonly record struct ActorClip(uint Version, uint MotionVersion, ushort ModelId, string BankKey, int ClipIndex, int StartFrame, int EndFrame,
                                          int LoopMode, int BlendFrames, int MotionId, int MotionOffset, int MotionFrames)
{
    public static readonly ActorClip None = new() { BankKey = "" };
}

// Bot: The frame FFX last decoded, the update it did, and how far its clock moved after, in clip frames.
internal readonly record struct ActorClipShown(uint Tick, float Frame, float Step);

// Bot: Whether the actor is talking, and the last babble a script started on it: Site is {event or battle}/{offset in its script}.
// Version changes with each babble, and is 0 before the first.
internal readonly record struct ActorBabble(bool Talking, uint Version, uint StartTick, string Site)
{
    public static readonly ActorBabble None = new() { Site = "" };
}
