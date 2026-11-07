using System;
using System.Collections.Generic;
using System.Text;

using Fahrenheit;
using Fahrenheit.FFX;

namespace FfxUe5;

internal enum DrawnCameraOrigin { None, Perspective, Backdrop }

// Bot: Proof-of-concept check. At each Present, compares the camera UE5 was handed for the frame at PostUpdate with
// the one FFX drew it with, and logs each run of frames by outcome, level, battle state, where the drawn camera came
// from and whether the handed one was built from game state. A run's first frame logs the drawn lens constants, and a
// mismatch run logs which block values differed.
internal sealed unsafe class EarlyCameraMismatchLog
{
    private const int BlockFloats = 48;
    private const int EyeAt = 12;
    private const int ProjectionAt = 32;
    private const float MatchTolerance = 1e-3f;

    private readonly FhLogger _logger;

    private string _runKey = "";
    private int _runFrames;
    private string _runFirst = "";
    private int _mismatchedWithGameCamera;

    public EarlyCameraMismatchLog(FhLogger logger) => _logger = logger;

    public void OnPresented(DrawnCameraOrigin origin, EarlyCameraSample published, ReadOnlySpan<float> drawn)
    {
        string state = origin == DrawnCameraOrigin.None ? "no-camera"
            : published.Block is null ? "none-published"
            : Matches(published.Block, drawn) ? "match" : "MISMATCH";

        string level = SceneIdentitySource.ReadLevelName();
        byte battle = Globals.Battle.btl->battle_state;
        string key = $"{state} level={level} battle={battle} origin={origin} fromGameState={published.FromGameState}";

        if (key != _runKey)
        {
            Flush();
            _runKey = key;
            _runFirst = origin == DrawnCameraOrigin.None ? ""
                : state == "MISMATCH" ? Describe(published.Block!, drawn)
                : $" lens=[{string.Join(",", Format(drawn[ProjectionAt..BlockFloats]))}]";
        }
        _runFrames++;

        if (state == "MISMATCH" && published.FromGameState && ++_mismatchedWithGameCamera % 30 == 1)
        {
            _logger.Warning($"[early-camera] the game camera handed to UE5 differs from the drawn one ({_mismatchedWithGameCamera} frames so far)");
        }
    }

    private void Flush()
    {
        if (_runFrames == 0) return;
        _logger.Info($"[early-camera] {_runKey} frames={_runFrames}{_runFirst}");
        _runFrames = 0;
    }

    private static bool Matches(float[] published, ReadOnlySpan<float> drawn)
    {
        for (int i = EyeAt; i < BlockFloats; i++)
        {
            if (i == EyeAt + 3) continue;
            if (Error(published[i], drawn[i]) > MatchTolerance) return false;
        }
        return true;
    }

    private static float Error(float published, float drawn) => MathF.Abs(published - drawn) / MathF.Max(1.0f, MathF.Abs(drawn));

    private static string Describe(float[] published, ReadOnlySpan<float> drawn)
    {
        var differing = new List<string>();
        for (int i = EyeAt; i < BlockFloats; i++)
        {
            if (i == EyeAt + 3) continue;
            if (Error(published[i], drawn[i]) > MatchTolerance) differing.Add($"{Name(i)}:{published[i]:G5}/{drawn[i]:G5}");
        }

        var text = new StringBuilder();
        text.Append($" differing(published/drawn)=[{string.Join(" ", differing)}]");
        text.Append($" drawn=[{string.Join(",", Format(drawn[EyeAt..BlockFloats]))}]");
        text.Append($" published=[{string.Join(",", Format(published.AsSpan(EyeAt, BlockFloats - EyeAt)))}]");
        return text.ToString();
    }

    private static string Name(int index) => index switch
    {
        < 16           => $"eye{index - EyeAt}",
        < ProjectionAt => $"view{(index - 16) / 4}{(index - 16) % 4}",
        _              => $"proj{(index - ProjectionAt) / 4}{(index - ProjectionAt) % 4}",
    };

    private static List<string> Format(ReadOnlySpan<float> values)
    {
        var formatted = new List<string>(values.Length);
        foreach (float value in values) formatted.Add(value.ToString("G5"));
        return formatted;
    }
}
