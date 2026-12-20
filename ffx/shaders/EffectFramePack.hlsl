// Bot: Packs captured stream-output vertices into the shared texture UE5 reads. Each 32-byte canonical
// vertex takes two RGBA32F texels:
//
//   texel 0: position.xyz, uv.x
//   texel 1: uv.y, color.rgb

ByteAddressBuffer   SourceVertices : register(t0);
RWTexture2D<float4> Destination    : register(u0);

cbuffer PackParams : register(b0)
{
    uint VertexCount;
    uint TextureWidth;
    uint VertexStrideBytes;
};

static const uint TexelsPerVertex  = 2;

// Bot: Captured vertex data is untrusted: unwritten stream-output tails and zeroed-matrix draws can
// carry NaN/Inf positions, which give UE NaN bounds and hang the GPU in its translucency pass.
// Draw regions always start on a multiple of 3, so a triangle is 3 consecutive vertices; if any
// of the three positions is non-finite the whole triangle collapses to a degenerate point.
bool TriangleHasNonFinitePosition(uint VertexIndex, uint StrideBytes)
{
    const uint TriangleBase = (VertexIndex / 3) * 3;
    bool NonFinite = false;

    [unroll]
    for (uint v = 0; v < 3; ++v)
    {
        const float3 P = asfloat(SourceVertices.Load3((TriangleBase + v) * StrideBytes));
        NonFinite = NonFinite || !all(isfinite(P));
    }
    return NonFinite;
}

[numthreads(64, 1, 1)]
void main(uint3 DispatchThreadId : SV_DispatchThreadID)
{
    const uint VertexIndex = DispatchThreadId.x;

    if (VertexIndex >= VertexCount)
    {
        return;
    }

    const uint ByteBase    = VertexIndex * VertexStrideBytes;

    // Bot: ByteAddressBuffer loads return raw bits; asfloat reinterprets without converting.
    const float3 Position = asfloat(SourceVertices.Load3(ByteBase +  0));
    const float2 Uv       = asfloat(SourceVertices.Load2(ByteBase + 12));
    const float3 Color    = asfloat(SourceVertices.Load3(ByteBase + 20));

    const bool Collapse = TriangleHasNonFinitePosition(VertexIndex, VertexStrideBytes);

    const uint FirstTexel = VertexIndex * TexelsPerVertex;

    const uint2 TexelA = uint2( FirstTexel      % TextureWidth,  FirstTexel      / TextureWidth);
    const uint2 TexelB = uint2((FirstTexel + 1) % TextureWidth, (FirstTexel + 1) / TextureWidth);

    Destination[TexelA] = Collapse ? float4(0.0f, 0.0f, 0.0f, 0.0f) : float4(Position, Uv.x);
    Destination[TexelB] = Collapse ? float4(0.0f, 0.0f, 0.0f, 0.0f) : float4(Uv.y, Color);
}
