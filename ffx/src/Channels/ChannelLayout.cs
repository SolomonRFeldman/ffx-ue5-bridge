namespace FfxUe5;

// Bot: State is the latest value, Store large pieces by key, Moments what happened in one update, Messages UE5's requests.
internal enum ChannelKind : uint { State = 1, Store, Moments, Messages }

// Bot: Shared memory of the channels, mirrored by the plugin's FFXChannelLayout.h. Each game has an endpoint naming its
// session, a new one each time it starts, and counting the channels it has opened. A channel is a GenerationalSection
// named by its sender's session: a header, the shape of its values, then the value. A store's section holds only its
// shape; its pieces are in a MirrorStore.
internal static class ChannelLayout
{
    public const uint Version = 1;

    public const string FfxEndpointName = "FFX_UE5_Channels_Ffx";
    public const string Ue5EndpointName = "FFX_UE5_Channels_Ue5";
    public const int    EndpointSize    = 16;
    public const int OffEndpointVersion  = 0;
    public const int OffEndpointSession  = 4; // Bot: 0 while the game has no channels open
    public const int OffEndpointProcess  = 8;
    public const int OffEndpointRevision = 12;

    public const int OffSequence    = 0; // Bot: odd while a value is being written
    public const int OffLength      = 4;
    public const int OffStamp       = 8; // Bot: moments: the update's frameId; messages: the FFX session they are for
    public const int OffKind        = 12;
    public const int OffShapeLength = 16;
    public const int OffShape       = 20;

    public const uint NoValue = uint.MaxValue;

    public static string SectionName(uint session, string channel) => $"FFX_UE5_Channel_{session}_{channel}";
    public static string StoreName(uint session, string channel)   => $"FFX_UE5_ChannelStore_{session}_{channel}";
}
