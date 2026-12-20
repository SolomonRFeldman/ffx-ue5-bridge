// Bot: What every effect capture geometry shader does to a vertex, whatever its pass-through layout.

// Bot: Dormant vfx carry a zeroed WorldViewProjection, which puts every vertex at clip (0,0,-1,0).
// Nothing recovers a position from that, so a w of exactly zero drops the triangle.
bool HasClipW(float4 A, float4 B, float4 C)
{
    return abs(A.w) > 0.0f && abs(B.w) > 0.0f && abs(C.w) > 0.0f;   // Bot: false on NaN too
}

// Bot: The 32-byte vertex has room for clip xyzw, uv and one more float - not three tint channels.
// Tint is COLOR0 * 2, so it is halved into 0..1, quantised to 8 bits and packed: r + g*256 + b*65536
// peaks at 2^24-1, which float32 represents exactly. Alpha rides uncompressed: FFX fades every
// particle through it, so dropping it makes particles pop on and off at full strength.
float4 ClipWAndPackedTint(float4 Clip, float4 Tint)
{
    float3 Halved = saturate(Tint.rgb * 0.5f);
    float3 Quant  = floor(Halved * 255.0f + 0.5f);
    float  Packed = Quant.r + Quant.g * 256.0f + Quant.b * 65536.0f;
    return float4(Clip.w, Packed, Tint.a, 0.0f);
}
