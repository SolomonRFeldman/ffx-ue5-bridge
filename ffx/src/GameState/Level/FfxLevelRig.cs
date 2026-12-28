using System.Numerics;

using Fahrenheit;

namespace FfxUe5;

// Bot: One of the rig's directional lights: its colour with intensity and fades applied, and the way it shines in
// render space.
internal readonly record struct FfxRigLight(Vector3 Colour, Vector3 Direction);

// Bot: The lighting FFX's renderer (FUN_006a6e30) gives every character in the room: three directional lights and an
// ambient (PhyreChrLitShader adds the ambient and each light's half-lambert squared). The room's map data sets it on
// load (FUN_0066eb20) and event scripts change it; FUN_006a6e90 folds intensity and fades into the Phyre lights read here.
// The ambient includes the shader's CharacterShadeColor x CharacterShadeCoeff, taking the actor's shade colour as white.
internal readonly record struct FfxLevelRig(FfxRigLight First, FfxRigLight Second, FfxRigLight Third, Vector3 Ambient)
{
    private const nint RendererRva = 0x8CCA84;

    private const int OffLightList     = 0xF0;
    private const int OffAmbientLight  = 0x18C;
    private const int OffLightColour   = 0x00;
    private const int OffLightIntensity = 0x24;
    private const int OffLightNode     = 0x10;
    private const int OffAmbientColour = 0xAC;
    private const int OffAmbientIntensity = 0x1A0;

    // Bot: FUN_006aaef0 sends CharacterShadeCoeff as the ambient intensity times this.
    private const float ShadeCoeffPerAmbientIntensity = 0.208125f;

    public static unsafe FfxLevelRig? Read()
    {
        byte* renderer = *(byte**)FhUtil.ptr_at<nint>(RendererRva);
        if (renderer is null) return null;

        byte* lightList = *(byte**)(renderer + OffLightList);
        byte* ambient   = *(byte**)(renderer + OffAmbientLight);
        if (lightList is null || ambient is null) return null;

        byte** lights = *(byte***)(lightList + 4);
        float shade = *(float*)(renderer + OffAmbientIntensity) * ShadeCoeffPerAmbientIntensity;
        return new FfxLevelRig(LightAt(lights[0]), LightAt(lights[1]), LightAt(lights[2]), *(Vector3*)(ambient + OffAmbientColour) + new Vector3(shade));
    }

    private static unsafe FfxRigLight LightAt(byte* light)
        => new(*(Vector3*)(light + OffLightColour) * *(float*)(light + OffLightIntensity), DirectionOf(*(float**)(light + OffLightNode)));

    // Bot: The light node's second row points toward the light: it is the negated base direction (renderer +0xF4)
    // turned by the light's yaw and pitch (FUN_006a7280). Fitted against FFX's own shading of Tidus in bsil05.
    private static unsafe Vector3 DirectionOf(float* node) => -new Vector3(node[4], node[5], node[6]);
}
