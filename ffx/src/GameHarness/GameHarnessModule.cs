using System;
using System.IO;
using System.Numerics;

using Fahrenheit;
using Fahrenheit.Events;

namespace FfxUe5;

// Bot: Lets ffx-game-harness observe and drive FFX: publishes a game snapshot every tick, and runs scripted pad input, warps,
// script save variable writes, battles and battle debug.
// Runs only when FFX was launched with GameHarnessLayout.LaunchFlag set.
[FhLoad(FhGameId.FFX)]
public sealed class GameHarnessModule : FhModule
{
    private readonly GameHarnessChannel _channel = new();
    private readonly PadScript         _pad     = new();
    private readonly PlayerSteering    _steering;
    private readonly MenuChoiceSource  _menuChoices = new();
    private readonly FrameMeter        _presents    = new();
    private RoomStateWriter?           _roomState;

    private const int PadPriority = int.MaxValue;

    private bool _ticked;
    private bool _unpublished;

    public GameHarnessModule() => _steering = new PlayerSteering(_pad);

    public override bool init(FhModContext mod_context, FileStream global_state_file)
    {
        if (Environment.GetEnvironmentVariable(GameHarnessLayout.LaunchFlag) == null)
        {
            _logger.Info($"[game-harness] off: {GameHarnessLayout.LaunchFlag} isn't set");
            return true;
        }

        _roomState = new RoomStateWriter(mod_context.Paths.ModDir.FullName);
        _channel.Open(_logger);
        _logger.Info($"[game-harness] channel {GameHarnessLayout.MmfName} open: {_channel.IsOpen}");
        FfxInput.Attach(_pad, PadPriority);
        _menuChoices.Install(this, _logger);

        FhApi.Events.Common.GameLoop.PostUpdate.subscribe(on_post_update);
        GameUpdate.Ended += BeginPublish;
        GameUpdate.Sent  += _ => Publish();
        RenderingEvents.PresentCalled.Subscribe(on_present_called);
        return true;
    }

    private void on_present_called(PresentCalledEventArgs e) => _presents.Count();

    private void on_post_update(UpdateLoopEventArgs e)
    {
        if (!_ticked)
        {
            _ticked = true;
            _logger.Info("[game-harness] first tick");
        }

        _pad.Tick();
        _steering.Tick();

        if (_channel.TakeRequest() is GameHarnessRequest request)
            _channel.Respond(Execute(request));

        _unpublished = true;
    }

    // Bot: The snapshot spans the update's channels crossing, as they hold the battle the harness shows with it.
    private void BeginPublish()
    {
        if (_unpublished) _channel.BeginPublish();
    }

    private void Publish()
    {
        if (!_unpublished) return;
        _unpublished = false;
        _channel.Publish(GameStateSource.Read(_pad, _steering.State, _menuChoices.Read(), _presents.Current()));
    }

    private GameHarnessResponse Execute(GameHarnessRequest request)
    {
        (GameHarnessCommand kind, uint[] args) = request;
        try
        {
            switch (kind)
            {
                case GameHarnessCommand.Hold:
                    _steering.Stop();
                    _pad.Hold(PadScript.FromWire(args[0], args.AsSpan(2, 4)), args[1]);
                    return GameHarnessResponse.Accepted;

                case GameHarnessCommand.ReleaseInput:
                    _steering.Stop();
                    _pad.Release();
                    return GameHarnessResponse.Accepted;

                case GameHarnessCommand.Steer:
                    _steering.Start(new Vector2(BitConverter.UInt32BitsToSingle(args[0]), BitConverter.UInt32BitsToSingle(args[1])), args[2]);
                    return GameHarnessResponse.Accepted;

                case GameHarnessCommand.Booster:
                    _pad.PressKeys(BoosterKeyFor((GameHarnessBooster)args[0]));
                    return GameHarnessResponse.Accepted;

                case GameHarnessCommand.Warp:
                    Fahrenheit.FFX.FhCall.AtelSetEventJump2.fnptr!((int)args[0], (int)args[1], (int)args[2]);
                    return GameHarnessResponse.Accepted;

                case GameHarnessCommand.SetSaveVar:
                    return Answer(ScriptSaveVariables.TryWrite((int)args[0], (int)args[1], args[2], _logger));

                case GameHarnessCommand.StartBattle:
                    return Answer(BattleStarter.TryStart(args[0], (byte)args[1], _logger));

                case GameHarnessCommand.BattleDebug:
                    return Answer(BattleDebug.TryApply((int)args[0], args[1] != 0, _logger));

                case GameHarnessCommand.WriteRoomState:
                    return Answer(_roomState!.TryWrite(GameHarnessLayout.UnpackRoomName(args), _logger));

                case GameHarnessCommand.LoadSave:
                    return Answer(SaveSlotLoader.TryLoad((int)args[0], _logger));

                default:
                    _logger.Warning($"[game-harness] unknown command {(uint)kind}");
                    return GameHarnessResponse.Rejected;
            }
        }
        catch (Exception ex)
        {
            _logger.Error($"[game-harness] {kind} threw: {ex}");
            return GameHarnessResponse.Error;
        }
    }

    private static GameHarnessResponse Answer(bool done) => done ? GameHarnessResponse.Accepted : GameHarnessResponse.Rejected;

    // Bot: The booster function keys as input manager bits FUN_00657140 tests for a fresh press.
    private static uint BoosterKeyFor(GameHarnessBooster booster) => booster switch
    {
        GameHarnessBooster.EncounterRate => 0x400000, // Bot: cycles DAT_00c421d8 normal -> tenfold -> none
        _ => throw new ArgumentOutOfRangeException(nameof(booster), booster, "no such booster"),
    };
}
