using System;
using System.Numerics;
using System.Threading;

using Fahrenheit;

namespace FfxUe5;

// Bot: Block is what UE5 is handed for the update; GameCameraSet when the game camera's view wasn't all zeros.
internal sealed record EarlyCameraSample(float[]? Block, bool GameCameraSet);

// Bot: FFX's camera for a game update, read at the end of the update in the cb0 block layout UE5
// reads, so UE5 can take it before FFX draws. The field and battle camera comes from game state. Its lens constants
// (depth terms, projection offset) come from the last frame drawn with it, except a painted room's offset, which is the
// update's own. On screens without it (title, credits, where its view is all zeros) the whole block is the last
// one FFX drew.
internal sealed unsafe class EarlyCamera
{
    // Bot: The field and battle camera's view matrix, row-vector convention, and FFX's PS2-style screen projection
    // after it, whose [1][1] is the screen distance in PS2 pixels.
    private const nint OffsetCameraView = 0x1F11440;
    private const nint OffsetScreenProjection = 0x1F11480;

    // Bot: Zero while FFX shows a painted room, whose picture is cropped to 336 of the PS2's 448 lines and fills the
    // screen (FUN_00651650 scales the projection by 4/3).
    private const nint OffsetShowsWholeHeight = 0x8CB9C0;

    // Bot: FFX's renderer, and how far down its picture it scrolls a painted room (FUN_0065d860 follows the player, the
    // second value adds to it), in screen heights.
    private const nint OffsetRenderer = 0x8CB9D8;
    private const int ScrollToPlayerAt = 0xF9BC;
    private const int AddedScrollAt = 0xF9C0;

    // Bot: How far up FFX moves the whole picture before a painted room's crop (FUN_0065e660, FUN_00668930), in half
    // screen heights. guad01 is drawn with one.
    private const int PictureShiftAt = 0xFA38;

    private const float Ps2HalfHeight = 224.0f;
    private const float PaintedRoomHalfHeight = 168.0f;
    private const float PaintedRoomZoom = Ps2HalfHeight / PaintedRoomHalfHeight;
    private const float AspectHeightOverWidth = 9.0f / 16.0f;

    private const int EyeAt = 12;
    private const int ViewAt = 16;
    private const int ProjectionAt = 32;

    // Bot: cb0's world has x,y negated against the static view, and its view space y,z.
    private static readonly float[] ViewRowFlip = [1, -1, -1, 1];
    private static readonly float[] ViewColumnFlip = [-1, -1, 1, 1];

    private float[]? _lastDrawn;
    private float[]? _lastDrawnWithGameCamera;

    // Bot: Game thread, as an update ends. The block is null until FFX has drawn a frame.
    public EarlyCameraSample Read()
    {
        Matrix4x4 view = *FhUtil.ptr_at<Matrix4x4>(OffsetCameraView);
        bool gameCameraSet = HasRotation(view);
        float[]? lens = Volatile.Read(ref _lastDrawnWithGameCamera);
        if (!gameCameraSet || lens is null)
        {
            return new EarlyCameraSample((float[]?)Volatile.Read(ref _lastDrawn)?.Clone(), gameCameraSet);
        }

        float screenDistance = FhUtil.ptr_at<Matrix4x4>(OffsetScreenProjection)->M22;

        var block = (float[])lens!.Clone();
        for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++)
            block[ViewAt + i * 4 + j] = ViewRowFlip[i] * view[j, i] * ViewColumnFlip[j];

        for (int j = 0; j < 3; j++)
        {
            float eye = 0;
            for (int i = 0; i < 3; i++) eye -= block[ViewAt + i * 4 + j] * block[ViewAt + i * 4 + 3];
            block[EyeAt + j] = eye;
        }

        bool paintedRoom = FhUtil.get_at<byte>(OffsetShowsWholeHeight) == 0;
        float scaleY = screenDistance / (paintedRoom ? PaintedRoomHalfHeight : Ps2HalfHeight);
        if (paintedRoom) block[ProjectionAt + 6] = PaintedRoomOffset();
        block[ProjectionAt + 5] = scaleY;
        block[ProjectionAt + 0] = scaleY * AspectHeightOverWidth;
        return new EarlyCameraSample(block, true);
    }

    // Bot: Render thread, at Present, with the block the frame was drawn with; withGameCamera when it was drawn
    // with the field or battle camera.
    public void NoteDrawn(ReadOnlySpan<float> drawn, bool withGameCamera)
    {
        float[] copy = drawn.ToArray();
        Volatile.Write(ref _lastDrawn, copy);
        if (withGameCamera) Volatile.Write(ref _lastDrawnWithGameCamera, copy);
    }

    private static float PaintedRoomOffset()
    {
        nint renderer = FhUtil.get_at<nint>(OffsetRenderer);
        float scroll = *(float*)(renderer + ScrollToPlayerAt) + *(float*)(renderer + AddedScrollAt);
        float pictureShift = *(float*)(renderer + PictureShiftAt);
        return 2.0f * scroll - (PaintedRoomZoom - 1.0f) - PaintedRoomZoom * pictureShift;
    }

    private static bool HasRotation(in Matrix4x4 view) =>
        view.M11 != 0 || view.M12 != 0 || view.M13 != 0 ||
        view.M21 != 0 || view.M22 != 0 || view.M23 != 0 ||
        view.M31 != 0 || view.M32 != 0 || view.M33 != 0;
}
