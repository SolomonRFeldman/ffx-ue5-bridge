// Bot: EffectCapture.hlsl for the effect vertex shaders that also emit the vertex's screen position as
// TEXCOORD3.zw, packed beside the UV (vfxsubstractshader3, whose pixel shader addresses the scene with
// it). The pass-through keeps TEXCOORD3 where that pixel shader reads it, so the capture copies move up
// to TEXCOORD4 and TEXCOORD5.

#include "EffectCaptureCommon.hlsli"

struct VertexOut
{
    float4 Clip     : SV_POSITION;
    float4 Tint     : TEXCOORD1;
    float2 Uv       : TEXCOORD0;
    float2 ScreenUv : TEXCOORD3;
    float3 Nrm      : TEXCOORD2;
};

struct Captured
{
    float4 Clip     : SV_POSITION;
    float4 Tint     : TEXCOORD1;
    float2 Uv       : TEXCOORD0;
    float2 ScreenUv : TEXCOORD3;
    float3 Nrm      : TEXCOORD2;
    float4 ClipXyz  : TEXCOORD4;
    float4 ClipW    : TEXCOORD5;
};

[maxvertexcount(3)]
void main(triangle VertexOut Input[3], inout TriangleStream<Captured> Stream)
{
    if (!HasClipW(Input[0].Clip, Input[1].Clip, Input[2].Clip)) return;

    [unroll]
    for (int i = 0; i < 3; ++i)
    {
        Captured Output;
        Output.Clip     = Input[i].Clip;
        Output.Tint     = Input[i].Tint;
        Output.Uv       = Input[i].Uv;
        Output.ScreenUv = Input[i].ScreenUv;
        Output.Nrm      = Input[i].Nrm;
        Output.ClipXyz  = Input[i].Clip.xyzw;
        Output.ClipW    = ClipWAndPackedTint(Input[i].Clip, Input[i].Tint);

        Stream.Append(Output);
    }
    Stream.RestartStrip();
}
