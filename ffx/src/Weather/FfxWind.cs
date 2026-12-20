using Fahrenheit;

namespace FfxUe5;

// Bot: The global wind FFX's cloth solver (FUN_00822de0) blows every cloth patch with: a strength and a direction in
// field space given as yaw and pitch in degrees. Room scripts set it on load; SG:EventjumpInit resets it to 0.01.
internal readonly record struct FfxWind(float Strength, float YawDegrees, float PitchDegrees)
{
    private const nint StrengthRva = 0xEFBC44;
    private const nint YawRva      = 0xEFBC48;
    private const nint PitchRva    = 0xEFBC4C;

    public static unsafe FfxWind Read()
        => new(*FhUtil.ptr_at<float>(StrengthRva), *FhUtil.ptr_at<float>(YawRva), *FhUtil.ptr_at<float>(PitchRva));
}
