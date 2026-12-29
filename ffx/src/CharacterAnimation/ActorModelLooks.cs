using System.Collections.Generic;
using System.Numerics;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;

using Fahrenheit;
using Fahrenheit.FFX;

namespace FfxUe5;

// Bot: A colour as FFX's shaders hold it, by the names Unreal's FLinearColor has.
internal struct LinearColour(float r, float g, float b, float a)
{
    public static readonly LinearColour White = new(1, 1, 1, 1);

    public float R = r;
    public float G = g;
    public float B = b;
    public float A = a;
}

// Bot: A character model's look as FFX last wrote it into the model's material constants, which UE5 reads as
// FFFXActorLookRecord. Colour is MaterialColour: the colour and alpha ChrLit multiplies the model by. HsvScale
// is hsv_scale (petrify). The vertex colour sweep (Threaten) tints each vertex by its render-space height y:
// lerp(Origin, Modify, saturate((y - HeightNow) / HeightGradient)), multiplied in like MaterialColour.
internal struct ActorModelLook
{
    // Bot: hsv_scale.w < 0 turns the shader's HSV step off.
    public static readonly ActorModelLook Neutral = new()
    {
        Colour                     = LinearColour.White,
        HsvScale                   = new Vector4(0, 0, 0, -1),
        VertexColourOrigin         = LinearColour.White,
        VertexColourModify         = LinearColour.White,
        VertexColourHeightGradient = 1,
    };

    public LinearColour Colour;
    public Vector4 HsvScale;
    public LinearColour VertexColourOrigin;
    public LinearColour VertexColourModify;
    public float   VertexColourHeightNow;
    public float   VertexColourHeightGradient;
}

// Bot: Remembers each character model's look by hooking every function FFX writes it through, as FFX keeps it nowhere
// but the material constants. MaterialColour has two writers, and the last call wins: the actor update's per-frame
// colour for every part (FUN_0063bb30) and a whole-model alpha (FUN_0063b810) spells write after it. The actor update
// writes the actor's shade colour times how lit FFX finds its spot; the look keeps only the shade, as the spot's light is
// FFX Room Lights' to give on the field, from the walkmesh shade, and nobody's in battle. Model addresses recycle, so a slot's replaced model is forgotten.
internal sealed unsafe class ActorModelLooks
{
    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate void d_SetPartColour(nint model, nint actor, float red, float green, float blue, float alpha);

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate void d_SetModelAlpha(nint model, int unused, float alpha);

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate void d_SetHsvScale(nint model, float hue, float saturation, float value, float enabled);

    // Bot: Each pointer may be null, leaving that constant as it was.
    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate void d_SetVertexColour(nint model, LinearColour* origin, LinearColour* modify, float* heightNow, float* heightGradient);

    private readonly FhLogger _logger;
    private readonly CachedCall<d_SetPartColour>   _setPartColour   = CachedCall<d_SetPartColour>.InFfx(0x23BB30);
    private readonly CachedCall<d_SetModelAlpha>   _setModelAlpha   = CachedCall<d_SetModelAlpha>.InFfx(0x23B810);
    private readonly CachedCall<d_SetHsvScale>     _setHsvScale     = CachedCall<d_SetHsvScale>.InFfx(0x243340);
    private readonly CachedCall<d_SetVertexColour> _setVertexColour = CachedCall<d_SetVertexColour>.InFfx(0x242110);
    private readonly Dictionary<nint, ActorModelLook> _byModel = new();
    private readonly object _gate = new();

    public ActorModelLooks(FhLogger logger)
    {
        _logger = logger;
    }

    public void Install(FhModule owner)
    {
        if (!_setPartColour.Hook(owner, h_set_part_colour)) _logger.Error("[model-look] FUN_0063bb30 hook failed; death fades won't reach UE5");
        if (!_setModelAlpha.Hook(owner, h_set_model_alpha)) _logger.Error("[model-look] FUN_0063b810 hook failed; spell fades won't reach UE5");
        if (!_setHsvScale.Hook(owner, h_set_hsv_scale)) _logger.Error("[model-look] FUN_00643340 hook failed; petrify won't reach UE5");
        if (!_setVertexColour.Hook(owner, h_set_vertex_colour)) _logger.Error("[model-look] FUN_00642110 hook failed; Threaten's tint won't reach UE5");
    }

    public ActorModelLook For(nint model)
    {
        lock (_gate) return _byModel.TryGetValue(model, out ActorModelLook look) ? look : ActorModelLook.Neutral;
    }

    public void Forget(nint model)
    {
        lock (_gate) _byModel.Remove(model);
    }

    private ref ActorModelLook LookOf(nint model)
    {
        ref ActorModelLook look = ref CollectionsMarshal.GetValueRefOrAddDefault(_byModel, model, out bool known);
        if (!known) look = ActorModelLook.Neutral;
        return ref look;
    }

    [UnmanagedCallConv(CallConvs = [ typeof(CallConvCdecl) ])]
    private void h_set_part_colour(nint model, nint actor, float red, float green, float blue, float alpha)
    {
        lock (_gate) LookOf(model).Colour = ActorArray.Holds(actor) ? ShadeOf((Actor*)actor, alpha) : new LinearColour(red, green, blue, alpha);
        _setPartColour.Next(model, actor, red, green, blue, alpha);
    }

    private static LinearColour ShadeOf(Actor* actor, float alpha) =>
        new(actor->chr_shade_r_vec.current, actor->chr_shade_g_vec.current, actor->chr_shade_b_vec.current, alpha);

    [UnmanagedCallConv(CallConvs = [ typeof(CallConvCdecl) ])]
    private void h_set_model_alpha(nint model, int unused, float alpha)
    {
        lock (_gate) LookOf(model).Colour = new LinearColour(1, 1, 1, alpha);
        _setModelAlpha.Next(model, unused, alpha);
    }

    [UnmanagedCallConv(CallConvs = [ typeof(CallConvCdecl) ])]
    private void h_set_hsv_scale(nint model, float hue, float saturation, float value, float enabled)
    {
        lock (_gate) LookOf(model).HsvScale = new Vector4(hue, saturation, value, enabled);
        _setHsvScale.Next(model, hue, saturation, value, enabled);
    }

    [UnmanagedCallConv(CallConvs = [ typeof(CallConvCdecl) ])]
    private void h_set_vertex_colour(nint model, LinearColour* origin, LinearColour* modify, float* heightNow, float* heightGradient)
    {
        lock (_gate)
        {
            ref ActorModelLook look = ref LookOf(model);
            if (origin != null)         look.VertexColourOrigin         = *origin;
            if (modify != null)         look.VertexColourModify         = *modify;
            if (heightNow != null)      look.VertexColourHeightNow      = *heightNow;
            if (heightGradient != null) look.VertexColourHeightGradient = *heightGradient;
        }
        _setVertexColour.Next(model, origin, modify, heightNow, heightGradient);
    }
}
