// Bot: Keeps the pixels of a replayed draw that FFX drew solid, by the alpha and depth the draw left there. Reads nothing
// from the vertex shader but its position, which every FFX vertex shader outputs first, so it links behind them all.

Texture2D<float4> DrawnAlpha : register(t0);
Texture2D<float>  DrawnDepth : register(t1);

static const float SolidAlpha = 0.9f;

// Bot: A few steps of a float near 1, in case the depth buffer rounds otherwise than the interpolated position.
static const float DepthRounding = 2.0e-7f;

void main(float4 Position : SV_POSITION)
{
    const int3 Texel = int3(Position.xy, 0);
    clip(DrawnAlpha.Load(Texel).a - SolidAlpha);

    // Bot: Nearer than what was drawn, so FFX's shader discarded it: a hole in front of the draw's own solid pixel.
    clip(Position.z - DrawnDepth.Load(Texel) + DepthRounding);
}
