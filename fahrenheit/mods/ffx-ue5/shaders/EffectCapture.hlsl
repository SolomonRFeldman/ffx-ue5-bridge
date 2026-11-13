// Bot: Stream-output pass-through for FFX effect draws. Their vertex shaders emit no world position -
// only SV_POSITION, a system value stream-output never receives (measured: it reads back as a
// constant (0,0,-1,0)). This copies it into an ordinary TEXCOORD and passes every original output
// through untouched, so the game renders exactly as before. One shader covers the whole family.

#include "EffectCaptureCommon.hlsli"

struct VertexOut
{
    float4 Clip : SV_POSITION;
    float4 Tint : TEXCOORD1;   // Bot: COLOR0 * 2 - PS2's 0x80 = 1.0
    float2 Uv   : TEXCOORD0;
    float3 Nrm  : TEXCOORD2;
};

struct Captured
{
    float4 Clip     : SV_POSITION;
    float4 Tint     : TEXCOORD1;
    float2 Uv       : TEXCOORD0;
    float3 Nrm      : TEXCOORD2;

    // Bot: Split across two semantics on purpose: a stream-output declaration naming one semantic twice
    // silently delivers only one entry. Both are float4 to stop fxc packing them into a neighbour's
    // spare components, which makes the stream-output entry fail with E_INVALIDARG.
    float4 ClipXyz  : TEXCOORD3;
    float4 ClipW    : TEXCOORD4;
};

[maxvertexcount(3)]
void main(triangle VertexOut Input[3], inout TriangleStream<Captured> Stream)
{
    if (!HasClipW(Input[0].Clip, Input[1].Clip, Input[2].Clip)) return;

    [unroll]
    for (int i = 0; i < 3; ++i)
    {
        Captured Output;
        Output.Clip    = Input[i].Clip;
        Output.Tint    = Input[i].Tint;
        Output.Uv      = Input[i].Uv;
        Output.Nrm     = Input[i].Nrm;
        Output.ClipXyz = Input[i].Clip.xyzw;
        Output.ClipW   = ClipWAndPackedTint(Input[i].Clip, Input[i].Tint);

        Stream.Append(Output);
    }
    Stream.RestartStrip();
}
