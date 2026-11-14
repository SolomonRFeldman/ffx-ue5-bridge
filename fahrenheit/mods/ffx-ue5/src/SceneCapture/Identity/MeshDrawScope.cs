using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;

using Fahrenheit;

namespace FfxUe5;

// Bot: Knows which PMesh segment is drawing: FFX's render-thread consumer issues each mesh's D3D draw
// nested inside one of these two calls, so the identity is the draw's own command, not a guess from timing.
internal sealed class MeshDrawScope
{
    // Bot: The consumer's (FUN_00615550) draws for command kinds 1 and 2, the only kinds that name a
    // mesh segment. Both __cdecl, verified by a plain RET.
    private const int DrawCommandRva          = 0x2144F0;
    private const int DrawInstancedCommandRva = 0x214610;

    // Bot: Into the command as the consumer passes it. The callees read the primitive type through it,
    // which sits at PMeshSegmentBase::m_primitiveType.
    private const int CommandSegmentOffset = 0x18;

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate void d_DrawCommand(nint context, nint command);

    private readonly FhLogger _logger;

    // Bot: Looked up once; see RenderingHooksModule.
    private d_DrawCommand? _drawCommandNext;
    private d_DrawCommand? _drawInstancedCommandNext;

    /// <summary>Bot: The segment being drawn, 0 outside a mesh command. Render thread only.</summary>
    public nint CurrentSegment { get; private set; }

    public MeshDrawScope(FhLogger logger) => _logger = logger;

    public bool Install(FhModule owner)
    {
        if (DrawCommand.hook(owner, h_draw_command) && DrawInstancedCommand.hook(owner, h_draw_instanced_command))
        {
            return true;
        }

        _logger.Warning("Draw command hooks failed; draws stay anonymous and nothing is suppressed.");
        return false;
    }

    private static FhCallHandle<d_DrawCommand> DrawCommand
        => new(new FhCallLocation("FFX.exe", DrawCommandRva));

    private static FhCallHandle<d_DrawCommand> DrawInstancedCommand
        => new(new FhCallLocation("FFX.exe", DrawInstancedCommandRva));

    [UnmanagedCallConv(CallConvs = [ typeof(CallConvCdecl) ])]
    private unsafe void h_draw_command(nint context, nint command)
    {
        CurrentSegment = *(nint*)(command + CommandSegmentOffset);

        (_drawCommandNext ??= DrawCommand.chain_from(h_draw_command).fnptr!)(context, command);

        CurrentSegment = 0;
    }

    [UnmanagedCallConv(CallConvs = [ typeof(CallConvCdecl) ])]
    private unsafe void h_draw_instanced_command(nint context, nint command)
    {
        CurrentSegment = *(nint*)(command + CommandSegmentOffset);

        (_drawInstancedCommandNext ??= DrawInstancedCommand.chain_from(h_draw_instanced_command).fnptr!)(context, command);

        CurrentSegment = 0;
    }
}
