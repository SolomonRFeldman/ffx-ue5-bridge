// Bot: Stream-output pass-through for the battle-transition shards. Same job as EffectCapture, against
// the other output signature FFX gives a screen-space draw: tint arrives as COLOR0 and there is no
// normal, so the two cannot share one geometry shader - D3D links these stages by semantic.

struct VertexOut
{
    float4 Clip : SV_POSITION;
    float4 Tint : COLOR0;
    float2 Uv   : TEXCOORD0;
};

struct Captured
{
    float4 Clip    : SV_POSITION;
    float4 Tint    : COLOR0;
    float2 Uv      : TEXCOORD0;

    // Bot: Split across two semantics on purpose: a stream-output declaration naming one semantic twice
    // silently delivers only one entry. Both are float4 to stop fxc packing them into a neighbour's
    // spare components, which makes the stream-output entry fail with E_INVALIDARG.
    float4 ClipXyz : TEXCOORD3;
    float4 ClipW   : TEXCOORD4;
};

[maxvertexcount(3)]
void main(triangle VertexOut Input[3], inout TriangleStream<Captured> Stream)
{
    [unroll]
    for (int i = 0; i < 3; ++i)
    {
        Captured Output;
        Output.Clip    = Input[i].Clip;
        Output.Tint    = Input[i].Tint;
        Output.Uv      = Input[i].Uv;
        Output.ClipXyz = Input[i].Clip.xyzw;

        // Bot: Packed exactly as EffectCapture does - halved here, doubled on the UE5 side - so both
        // capture paths land on the one 32-byte vertex the effect stream carries.
        float3 Tint   = saturate(Input[i].Tint.rgb * 0.5f);
        float3 Quant  = floor(Tint * 255.0f + 0.5f);
        float  Packed = Quant.r + Quant.g * 256.0f + Quant.b * 65536.0f;

        Output.ClipW = float4(Input[i].Clip.w, Packed, Input[i].Tint.a, 0.0f);

        Stream.Append(Output);
    }
    Stream.RestartStrip();
}
