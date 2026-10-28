namespace FfxUe5;

internal readonly record struct GameHarnessSnapshot(
    string LevelName,
    ushort RoomId,
    ushort MapNo,
    ushort StoryProgress,
    int    EventId,
    bool   InBattle,
    uint   ScriptTicksLeft,
    uint   ScriptedPolls,
    MessageChoice? Choice,
    PlayerPose?    Player,
    float          StickForwardYaw,
    byte           BattleState,
    SteerState     Steer,
    byte           EncounterRate);
