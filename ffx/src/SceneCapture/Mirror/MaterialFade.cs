namespace FfxUe5;

// Bot: Whether FFX is fading a whole draw, by the alpha it gives the draw's material.
internal sealed class MaterialFade
{
    private const float SolidMaterialAlpha = 0.9f;

    private readonly BoundPixelConstants _constants;
    private readonly SceneMaterialParameters _parameters;

    public MaterialFade(BoundPixelConstants constants, SceneMaterialParameters parameters)
    {
        _constants  = constants;
        _parameters = parameters;
    }

    public bool IsFading(nint pixelShader) =>
        _parameters.TryGetMaterialColourOffset(pixelShader, out uint colourOffset)
        && _constants.TryOpen(out PixelConstants constants)
        && constants.TryRead(colourOffset + 3 * sizeof(float), out float materialAlpha)
        && materialAlpha < SolidMaterialAlpha;
}
