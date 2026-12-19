using Windows.Win32.Graphics.Direct3D11;

using Fahrenheit;

namespace FfxUe5;

// Bot: What GDraw is doing with a draw: nothing, drawing its frame, or building an intermediate.
internal enum IggyDraw { No, MainTarget, Offscreen }

// Bot: Identifies the draws of FFX's second UI renderer, Iggy. Its D3D11 backend GDraw creates three
// input layouts at startup and binds one for every draw it issues, so a draw bound to one is Iggy's.
internal static unsafe class IggyDrawProbe
{
    // Bot: The GDraw context FUN_00A35780 allocates and publishes. FUN_00A34CC0 fills its input layouts in
    // three consecutive slots from 0x260; FUN_00A387E0 and FUN_00A36090 index that table to bind one.
    private const nint GDrawContextPointer    = 0x16858B4;
    private const nint InputLayoutTableOffset = 0x260;
    private const nint RenderStackTopOffset   = 0xAAC;
    private const int  InputLayoutCount       = 3;

    public static IggyDraw Classify(ID3D11DeviceContext* deviceContext)
    {
        nint gdrawContext = *FhUtil.ptr_at<nint>(GDrawContextPointer);
        if (!FfxPointer.Plausible(gdrawContext)) return IggyDraw.No;

        if (!BindsGDrawInputLayout(deviceContext, gdrawContext)) return IggyDraw.No;

        return DrawsToMainTarget(gdrawContext) ? IggyDraw.MainTarget : IggyDraw.Offscreen;
    }

    private static bool BindsGDrawInputLayout(ID3D11DeviceContext* deviceContext, nint gdrawContext)
    {
        nint inputLayout = 0;
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_IAGetInputLayout(deviceContext)
            .fnptr!(deviceContext, &inputLayout);
        if (inputLayout == 0) return false;

        try
        {
            nint* gdrawLayouts = (nint*)(gdrawContext + InputLayoutTableOffset);
            for (int slot = 0; slot < InputLayoutCount; slot++)
                if (gdrawLayouts[slot] == inputLayout) return true;

            return false;
        }
        finally
        {
            FfxD3D11Calls.ComRelease(inputLayout).fnptr!(inputLayout);
        }
    }

    // Bot: Iggy renders masks, filters and cached surfaces into offscreen targets and composites the
    // result, so only the draws aimed at its main target belong in the mirror. The render stack's top
    // holds the offscreen surface being drawn into, null at top level (FUN_00A3B590).
    private static bool DrawsToMainTarget(nint gdrawContext)
    {
        nint renderStackTop = *(nint*)(gdrawContext + RenderStackTopOffset);
        return FfxPointer.Plausible(renderStackTop) && *(nint*)renderStackTop == 0;
    }
}
