// Bot: Stream-output pass-through for FFX effect draws. Their vertex shaders emit no world position -
// only SV_POSITION, a system value stream-output never receives (measured: it reads back as a
// constant (0,0,-1,0)). This copies it into an ordinary TEXCOORD and passes every original output
// through untouched, so the game renders exactly as before. One shader covers the whole family.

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
    // Bot: FFX draws dormant and mid-spawn particles whose clip w is zero or negative, and its rasteriser
    // discards them for free. The consumer divides by that w to recover a world position, so
    // transporting them would turn a discarded triangle into one stretched arbitrarily far.
    [unroll]
    for (int c = 0; c < 3; ++c)
    {
        if (!(Input[c].Clip.w > 0.0f))
        {
            return;
        }
    }

    [unroll]
    for (int i = 0; i < 3; ++i)
    {
        Captured Output;
        Output.Clip    = Input[i].Clip;
        Output.Tint    = Input[i].Tint;
        Output.Uv      = Input[i].Uv;
        Output.Nrm     = Input[i].Nrm;
        Output.ClipXyz = Input[i].Clip.xyzw;

        // Bot: The 32-byte vertex has room for clip xyzw, uv and one more float - not three tint
        // channels. Tint is COLOR0 * 2, so it is halved into 0..1, quantised to 8 bits and packed:
        // r + g*256 + b*65536 peaks at 2^24-1, which float32 represents exactly.
        float3 Tint   = saturate(Input[i].Tint.rgb * 0.5f);
        float3 Quant  = floor(Tint * 255.0f + 0.5f);
        float  Packed = Quant.r + Quant.g * 256.0f + Quant.b * 65536.0f;

        // Bot: Alpha rides uncompressed: FFX fades every particle through it, so dropping it makes
        // particles pop on and off at full strength instead of fading.
        Output.ClipW = float4(Input[i].Clip.w, Packed, Input[i].Tint.a, 0.0f);

        Stream.Append(Output);
    }
    Stream.RestartStrip();
}
