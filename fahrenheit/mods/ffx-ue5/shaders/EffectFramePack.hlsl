// Bot: Packs captured stream-output vertices into the shared texture UE5 reads. Each 32-byte canonical
// vertex takes two RGBA32F texels:
//
//   texel 0: position.xyz, uv.x
//   texel 1: uv.y, color.rgb
//
// Row 0 is reserved for the header/draw table/camera tail and row 1 for the effect constants the CPU
// writes; vertex texels begin at row 2.

ByteAddressBuffer   SourceVertices : register(t0);
RWTexture2D<float4> Destination    : register(u0);

cbuffer PackParams : register(b0)
{
    uint VertexCount;
    uint TextureWidth;
    uint VertexStrideBytes;
    uint CameraPresent;
    uint FrameSerial;
    uint DrawCount;
};

// One span per draw, copied out of the game's cb0 at draw time.
StructuredBuffer<float4> MaterialColours : register(t1);

// Which span slot each published draw used; -1 when the shader has no MaterialColour.
StructuredBuffer<int> MaterialSlots : register(t2);

// x = AlphaThreshold.
StructuredBuffer<float4> MaterialScalars : register(t3);

// The first 48 floats of any world shader's cb0 - the camera block (eye at [12..14], view at
// [16..31], projection at [32..47]). Binding the captured cb0 directly means the camera in the
// header row is by construction the one that rendered the packed geometry, so camera and geometry
// can never arrive with different latencies.
cbuffer CameraBlock : register(b1)
{
    float4 Camera[12];
};

static const uint TexelsPerVertex  = 2;
static const uint FirstVertexRow   = 2;
static const uint TexelsPerDraw    = 3;

// Captured vertex data is untrusted: unwritten stream-output tails and zeroed-matrix draws can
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

// Camera tail layout in row 0: flag texel at (TextureWidth-13), then the 12 block texels. The
// CPU-written draw table is capped to stay clear of it.
static const uint CameraTexelCount = 13;

[numthreads(64, 1, 1)]
void main(uint3 DispatchThreadId : SV_DispatchThreadID)
{
    const uint LocalIndex = DispatchThreadId.x;

    // Bot: One thread per draw fills that draw's material texel. Not gated on VertexCount: a frame
    // can have draws and a camera but no vertices.
    if (LocalIndex < DrawCount)
    {
        const int  Slot         = MaterialSlots[LocalIndex];
        const uint MaterialTexel = 1 + LocalIndex * TexelsPerDraw + 1;

        Destination[uint2(MaterialTexel, 0)] =
            Slot >= 0 ? MaterialColours[Slot] : float4(1.0f, 1.0f, 1.0f, 1.0f);
        Destination[uint2(MaterialTexel + 1, 0)] =
            Slot >= 0 ? MaterialScalars[Slot] : float4(0.0f, 0.0f, 0.0f, 0.0f);
    }

    // One thread carries the camera into row 0's tail. The flag texel repeats the frame serial so
    // the consumer can reject a tail that belongs to a different publish than the header it read.
    if (LocalIndex == 0 && CameraPresent != 0)
    {
        const uint TailBase = TextureWidth - CameraTexelCount;
        Destination[uint2(TailBase, 0)] = float4(1.0f, (float)FrameSerial, 0.0f, 0.0f);

        [unroll]
        for (uint i = 0; i < 12; ++i)
        {
            Destination[uint2(TailBase + 1 + i, 0)] = Camera[i];
        }
    }

    if (LocalIndex >= VertexCount)
    {
        return;
    }

    const uint VertexIndex = LocalIndex;
    const uint ByteBase    = VertexIndex * VertexStrideBytes;

    // ByteAddressBuffer loads return raw bits; asfloat reinterprets without converting.
    const float3 Position = asfloat(SourceVertices.Load3(ByteBase +  0));
    const float2 Uv       = asfloat(SourceVertices.Load2(ByteBase + 12));
    const float3 Color    = asfloat(SourceVertices.Load3(ByteBase + 20));

    const bool Collapse = TriangleHasNonFinitePosition(VertexIndex, VertexStrideBytes);

    const uint FirstTexel = VertexIndex * TexelsPerVertex;

    const uint2 TexelA = uint2( FirstTexel      % TextureWidth, FirstVertexRow + ( FirstTexel      / TextureWidth));
    const uint2 TexelB = uint2((FirstTexel + 1) % TextureWidth, FirstVertexRow + ((FirstTexel + 1) / TextureWidth));

    Destination[TexelA] = Collapse ? float4(0.0f, 0.0f, 0.0f, 0.0f) : float4(Position, Uv.x);
    Destination[TexelB] = Collapse ? float4(0.0f, 0.0f, 0.0f, 0.0f) : float4(Uv.y, Color);
}
