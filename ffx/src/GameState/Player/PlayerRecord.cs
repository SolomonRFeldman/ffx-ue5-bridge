namespace FfxUe5;

// Bot: The channel ffx.player. ActorSlot is the actor the player controls, -1 when there is none.
internal readonly record struct PlayerRecord(bool HeldByScript, bool InBattle, int ActorSlot);
