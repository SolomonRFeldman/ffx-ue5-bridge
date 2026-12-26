using System.Numerics;

namespace FfxUe5;

// Bot: A piece of the store ffx.realized-looks, read as the plugin's FFXRealizedLooks.h: how FFX draws each segment of a
// model it has drawn since the model was realized. Texture ids name the FFX_GPU_Texture_<session>_<id> shares, -1 none.
internal readonly record struct RealizedLooks(uint Session, RealizedSegmentLook[] Segments);

internal readonly record struct RealizedSegmentLook(ushort Mesh, ushort Segment, bool Hidden, SegmentPaint Paint, TexturePatch[] Patches);

internal readonly record struct SegmentPaint(int TextureId, float AlphaThreshold, MaterialColour MaterialColour, bool Blends);

internal readonly record struct MaterialColour(float R, float G, float B, float A);

// Bot: A CHR_TEXTURE_ANIMATION patch. Rect is its translation u, v and scale u, v. One without a texture weighs 0.
internal readonly record struct TexturePatch(int TextureId, Vector4 Rect, float Weight);
