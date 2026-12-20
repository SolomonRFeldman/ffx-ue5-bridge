namespace FfxUe5;

// Bot: How a backdrop layer's captured clip z maps back to a view distance: ndc = B - A/distance.
// Read off scene.ViewProjection2, which is the only place that relationship exists.
internal readonly record struct BackdropDepth(float A, float B, bool HasValues);
