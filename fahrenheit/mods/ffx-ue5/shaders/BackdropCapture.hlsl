// Bot: Stream-output pass-through for PhyrePrerenderedShader's backdrop layers, whose registers
// order TEXCOORD0 before TEXCOORD1 - linkage is positional, so the effect shader cannot serve.
// Clip z is the layer's authored depth (scene.ViewProjection2); w is 1, the xy matrix being
// orthographic. ClipW packs (w, 0, 0, 0); SO declarations need split, unpacked float4s.

struct VertexOut
{
    float4 Clip  : SV_POSITION;
    float2 Uv    : TEXCOORD0;
    float4 World : TEXCOORD1;
    float3 Nrm   : TEXCOORD2;
};

struct Captured
{
    float4 Clip    : SV_POSITION;
    float2 Uv      : TEXCOORD0;
    float4 World   : TEXCOORD1;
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
        Output.Uv      = Input[i].Uv;
        Output.World   = Input[i].World;
        Output.Nrm     = Input[i].Nrm;
        Output.ClipXyz = Input[i].Clip.xyzw;

        Output.ClipW = float4(Input[i].Clip.w, 0.0f, 0.0f, 0.0f);

        Stream.Append(Output);
    }
    Stream.RestartStrip();
}
