// Bot: Stream-output pass-through for chry0shadow, FFX's projected character shadow, whose
// registers put COLOR0 where the other families put a TEXCOORD - linkage is positional, so it
// needs its own shader. The transform is perspective, so w varies and travels in ClipW's first
// component, matching the effect capture; SO declarations need split, unpacked float4s.

struct VertexOut
{
    float4 Clip  : SV_POSITION;
    float4 Color : COLOR0;
    float2 Uv    : TEXCOORD0;
    float3 Nrm   : TEXCOORD2;
};

struct Captured
{
    float4 Clip    : SV_POSITION;
    float4 Color   : COLOR0;
    float2 Uv      : TEXCOORD0;
    float3 Nrm     : TEXCOORD2;

    float4 ClipXyz : TEXCOORD3;
    float4 ClipW   : TEXCOORD4;
};

[maxvertexcount(3)]
void main(triangle VertexOut Input[3], inout TriangleStream<Captured> Stream)
{
    [unroll]
    for (int c = 0; c < 3; ++c)
    {
        if (!(abs(Input[c].Clip.w) > 0.0f))
        {
            return;
        }
    }

    [unroll]
    for (int i = 0; i < 3; ++i)
    {
        Captured Output;
        Output.Clip    = Input[i].Clip;
        Output.Color   = Input[i].Color;
        Output.Uv      = Input[i].Uv;
        Output.Nrm     = Input[i].Nrm;
        Output.ClipXyz = Input[i].Clip.xyzw;

        Output.ClipW = float4(Input[i].Clip.w, 0.0f, 0.0f, 0.0f);

        Stream.Append(Output);
    }
    Stream.RestartStrip();
}
