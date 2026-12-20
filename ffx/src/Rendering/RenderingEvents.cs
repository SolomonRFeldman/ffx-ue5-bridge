using System;

namespace FfxUe5;

// Bot: The game's real device, context and swap chain, once D3D11CreateDeviceAndSwapChain returns them.
internal readonly ref struct PlatformBoundEventArgs
{
    public nint Device        { get; init; }
    public nint DeviceContext { get; init; }
    public nint SwapChain     { get; init; }
}

internal readonly ref struct DrawEventArgs
{
    public uint VertexCount         { get; init; }
    public uint StartVertexLocation { get; init; }
    public nint BoundPixelShader    { get; init; }
    public nint DeviceContext       { get; init; }
}

internal readonly ref struct DrawIndexedEventArgs
{
    public uint IndexCount         { get; init; }
    public uint StartIndexLocation { get; init; }
    public int  BaseVertexLocation { get; init; }
    public nint BoundPixelShader   { get; init; }
    public nint DeviceContext      { get; init; }
}

internal readonly ref struct PixelShaderCreatedEventArgs
{
    public nint               PixelShader { get; init; }
    public ReadOnlySpan<byte> Bytecode    { get; init; }
}

internal readonly ref struct VertexShaderCreatedEventArgs
{
    public nint               VertexShader { get; init; }
    public ReadOnlySpan<byte> Bytecode     { get; init; }
}

internal readonly ref struct TextureCreatedEventArgs
{
    public nint Texture { get; init; }
    public uint Width   { get; init; }
    public uint Height  { get; init; }
    public uint Format  { get; init; }

    // Bot: Mip 0 of the creation-time initial data; empty if none. Valid only while the event is raised.
    public ReadOnlySpan<byte> InitialData { get; init; }
}

// Bot: Raised on the render thread just before IDXGISwapChain::Present.
internal readonly ref struct PresentCalledEventArgs
{
}

// Bot: The D3D11 events RenderingHooksModule raises, at the D3D11 API boundary rather than at any game function.
internal static class RenderingEvents
{
    public static readonly RenderingEvent<PlatformBoundEventArgs>       PlatformBound       = new();

    // Bot: Once, on the render thread in the first Present: Fahrenheit's Present hook and ImGui context exist by then, so
    // hooks installed here run inside Fahrenheit's.
    public static readonly RenderingEvent<PlatformBoundEventArgs>       PresentBound        = new();

    public static readonly RenderingEvent<DrawEventArgs>                Draw                = new();
    public static readonly RenderingEvent<DrawIndexedEventArgs>         DrawIndexed         = new();
    public static readonly RenderingEvent<PixelShaderCreatedEventArgs>  PixelShaderCreated  = new();
    public static readonly RenderingEvent<VertexShaderCreatedEventArgs> VertexShaderCreated = new();
    public static readonly RenderingEvent<TextureCreatedEventArgs>      TextureCreated      = new();
    public static readonly RenderingEvent<PresentCalledEventArgs>       PresentCalled       = new();
}
