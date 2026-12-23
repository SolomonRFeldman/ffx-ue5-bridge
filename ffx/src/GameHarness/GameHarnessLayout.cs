using System;
using System.Runtime.InteropServices;
using System.Text;

namespace FfxUe5;

// Bot: Wire layout of FFX_UE5_GameHarness, compiled into both the mod and ffx-game-harness, so it holds no Fahrenheit types.
// The mod publishes Tick and a seqlocked snapshot every game tick. The harness writes one command, bumping
// RequestSeq last; the mod answers with ResponseCode, then ResponseSeq = RequestSeq.
// The harness runs main's build and the mod a worktree's, so a layout version changes only when an older mod would be
// misread: data goes in SnapshotPayload, or here in space an older mod leaves, with a SnapshotPayload field to say it's there.
internal static class GameHarnessLayout
{
    // Bot: Without it in the environment both halves stay off. Mirrored by FFXGameHarnessTraceChannel::LaunchFlag.
    public const string LaunchFlag    = "FFX_UE5_GAMEHARNESS";
    public const string MmfName       = "FFX_UE5_GameHarness";
    public const int    MmfSize       = 1024;
    public const uint   LayoutVersion = 8;

    public const int OffLayoutVersion = 0;
    public const int OffTick          = 4;
    public const int OffSession       = 8;

    public const int OffSnapshotVersion = 16;
    public const int OffRoomId          = 20;
    public const int OffMapNo           = 22;
    public const int OffStoryProgress   = 24;
    public const int OffInBattle        = 26;
    public const int OffChoiceWindow    = 27; // Bot: a message window 0-7 or a MenuWindow; NoChoice when no menu waits on the player
    public const int OffEventId         = 28;
    public const int OffScriptTicksLeft = 32;
    public const int OffScriptedPolls   = 36; // Bot: pad polls scripted input has reached, ever
    public const int OffTextSession     = 40; // Bot: the SnapshotTextLayout generation holding this snapshot's text
    public const int OffTextGeneration  = 44;
    public const int OffChoiceCursor    = 48;
    public const int OffPlayerPresent   = 49;
    public const int OffBattleState     = 50; // Bot: Btl+0x10 as FFX holds it, raw
    public const int OffSteerState      = 51; // Bot: SteerState
    public const int OffEncounterRate   = 52; // Bot: DAT_00c421d8, the encounter booster: 0 none, 1 normal, 2 tenfold

    // Bot: Player floats are field units with y down; yaws are atan2(z, x) radians.
    public const int OffPlayerTriangle  = 54; // Bot: i16, the walkmesh triangle under the player, -1 off it
    public const int OffPlayerX         = 56;
    public const int OffPlayerY         = 60;
    public const int OffPlayerZ         = 64;
    public const int OffPlayerFacing    = 68;
    public const int OffStickForwardYaw = 72; // Bot: the ground direction stick-up walks, from the camera

    public const byte NoChoice = 0xFF;

    // Bot: Battle character slots: the party and aeons below FirstMonsterChr, the encounter's monsters from it.
    public const byte NoChr           = 0xFF;
    public const byte FirstMonsterChr = 0x14;
    public const int  BattleChrCount  = 0x1F;

    public const int OffRequestSeq  = 256;
    public const int OffCommandKind = 260;
    public const int OffArgs        = 264; // Bot: ArgCount u32s
    public const int ArgCount       = 6;

    public const int OffResponseSeq  = 288;
    public const int OffResponseCode = 292;
    public const int OffResponseTick = 296; // Bot: the first tick published after the command ran

    // Bot: Per battle character slot f32 x, z and facing, as the player's; set for the battle's combatants, x NaN
    // without an actor.
    public const int OffBattlePlaces = 304;
    public const int BattlePlaceSize = 12;

    // Bot: Relative to the deployed mod folder (fahrenheit/mods/ffx-ue5-bridge).
    public const string RoomStateFile = "harness/room_state.json";

    public static uint[] PackRoomName(string room)
    {
        byte[] bytes = new byte[ArgCount * 4];
        if (room.Length >= bytes.Length || Encoding.ASCII.GetBytes(room, bytes) != room.Length)
            throw new ArgumentException($"room name '{room}' isn't ASCII under {bytes.Length} characters");
        return MemoryMarshal.Cast<byte, uint>(bytes).ToArray();
    }

    public static string UnpackRoomName(uint[] args)
    {
        ReadOnlySpan<byte> bytes = MemoryMarshal.AsBytes(args.AsSpan());
        int end = bytes.IndexOf((byte)0);
        return Encoding.ASCII.GetString(end < 0 ? bytes : bytes[..end]);
    }

    // Bot: Hold: Arg0 = button mask in ButtonNames bit order, Arg1 = ticks, Arg2-5 = LX, LY, RX, RY as float bits.
    // Warp: Arg0 = room, Arg1 = entrance, Arg2 = fade (0 or 1).
    // Steer: Arg0 / Arg1 = target x / z as float bits, Arg2 = ticks before giving up.
    // Booster: Arg0 = GameHarnessBooster, pressed for one pad poll.
    // SetSaveVar: Arg0 = script save offset (as atel var tables carry it), Arg1 = width in bytes (1, 2, 4), Arg2 = value.
    // StartBattle: Arg0 = encounter id (field << 16 | encounter), Arg1 = screen transition (scripts pass 0 or 1).
    // BattleDebug: Arg0 = BtlDbgFlagId, Arg1 = on (0 or 1).
    // WriteRoomState: Args = a room folder (e.g. bsil05) as PackRoomName packs it; the mod writes RoomStateFile.
    // LoadSave: Args[0] = a save slot of Fahrenheit's active save set (0 the auto save); the mod loads it and jumps to its room.
    public static readonly string[] ButtonNames =
    {
        "Square", "Cross", "Circle", "Triangle", "L1", "R1", "L2", "R2",
        "Select", "Start", "L3", "R3", "DPadUp", "DPadRight", "DPadDown", "DPadLeft",
    };
}

internal enum GameHarnessCommand : uint
{
    None         = 0,
    Hold         = 1,
    Warp         = 2,
    ReleaseInput = 3,
    Steer        = 4,
    Booster      = 5,
    SetSaveVar   = 6,
    StartBattle  = 7,
    BattleDebug  = 8,
    WriteRoomState = 9,
    LoadSave     = 10,
}

// Bot: The booster toggles FFX binds to function keys.
internal enum GameHarnessBooster : uint
{
    EncounterRate = 1,
}

// Bot: OffChoiceWindow's values past FFX's eight message windows, for the menus it keeps elsewhere.
internal enum MenuWindow : byte
{
    SaveList       = 8,
    SaveConfirm    = 9,
    TkConfirm      = 10,
    TkList         = 11,
    PauseCommands  = 12,
    BattleCommands = 13,
    BattleGrid     = 14, // Bot: a battle list two columns wide (magic, items)
    BattlePartyChange = 15,
}

internal enum SteerState : byte
{
    Idle     = 0,
    Steering = 1,
    Arrived  = 2,
    TimedOut = 3,
    NoPlayer = 4,
    NoCamera = 5, // Bot: the camera's view matrix has no ground axes (cutscene, title)
}

internal enum GameHarnessResponse : uint
{
    None     = 0,
    Accepted = 1,
    Rejected = 2,
    Error    = 3,
}

// Bot: FFX_UE5_GameHarnessWalkmesh, a generational section holding the room's walkmesh as FFX keeps it: VpaTri triangles
// (3 vertex indices, 3 neighbour indices across edges v0-v1, v1-v2, v2-v0 with -1 a wall, then flags: bits 0-6
// the group, 7-8 the battle zone), then VpaVertex vertices (x, y, z, pad as i16, field units times Scale).
internal static class WalkmeshLayout
{
    public const string AnchorName    = "FFX_UE5_GameHarnessWalkmesh";
    public const uint   LayoutVersion = 1;

    public const int OffTriangleCount = 0;
    public const int OffVertexCount   = 4;
    public const int OffScale         = 8;
    public const int OffGroupRemap    = 16; // Bot: u32 per group from FirstRemappedGroup, what a script remapped it to
    public const int OffTriangles     = OffGroupRemap + RemappedGroupCount * 4;

    public const int TriangleSize = 16;
    public const int VertexSize   = 8;

    public const int FirstRemappedGroup = 0x31;
    public const int RemappedGroupCount = 16;
}

// Bot: FFX_UE5_GameHarnessExits, a generational section holding the room's exits: u32 count, then per exit u16 script worker,
// u8 armed, u8 destination count, its trigger segment's start and end (3 f32 each, field units, y down), then per
// destination i16 room and i16 entrance (-1 where the script computes it).
internal static class ExitsLayout
{
    public const string AnchorName    = "FFX_UE5_GameHarnessExits";
    public const uint   LayoutVersion = 1;

    public const int OffExitCount    = 0;
    public const int OffExits        = 4;
    public const int ExitHeaderSize  = 28;
    public const int DestinationSize = 4;

    public const int OffExitArmed            = 2;
    public const int OffExitDestinationCount = 3;
    public const int OffExitStart            = 4;
    public const int OffExitEnd              = 16;
    public const int OffDestinationEntrance  = 2;
}

// Bot: FFX_UE5_GameHarnessText, a generational section holding a SnapshotPayload: u32 byte count, then its JSON.
internal static class SnapshotTextLayout
{
    public const string AnchorName    = "FFX_UE5_GameHarnessText";
    public const uint   LayoutVersion = 4;

    public const int OffJsonBytes = 0;
    public const int OffJson      = 4;
}
