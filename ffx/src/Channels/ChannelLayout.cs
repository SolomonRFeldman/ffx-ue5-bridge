namespace FfxUe5;

// Bot: State is the latest value, Event what happened, Store large pieces by key.
internal enum ChannelKind : uint { State = 1, Event, Store }

// Bot: Shared memory of the channels, mirrored by the plugin's FFXChannelLayout.h, as the rest of this folder is by the
// plugin's of the same names. Each game has an endpoint naming its session, a new one each time it starts, and counting the
// channels it has opened and the times it has sent. A channel is a GenerationalSection named by its sender's session: a
// header, the shape of its values, then the value. A store's section holds only its shape; its pieces are in a mirror store.
internal static class ChannelLayout
{
    public const uint Version = 2;

    public const string FfxEndpointName = "FFX_UE5_Channels_Ffx";
    public const string Ue5EndpointName = "FFX_UE5_Channels_Ue5";
    public const int    EndpointSize    = 20;
    public const int OffEndpointVersion  = 0;
    public const int OffEndpointSession  = 4; // Bot: 0 while the game has no channels open
    public const int OffEndpointProcess  = 8;
    public const int OffEndpointRevision = 12;
    public const int OffEndpointSend     = 16;

    public const int OffSequence    = 0; // Bot: odd while a value is being written
    public const int OffLength      = 4;
    public const int OffSend        = 8;  // Bot: events: the send they went in
    public const int OffReceiver    = 12; // Bot: events: the session they are for
    public const int OffKind        = 16;
    public const int OffShapeLength = 20;
    public const int OffShape       = 24;

    public const uint NoValue = uint.MaxValue;

    public static string SectionName(uint session, string channel) => $"FFX_UE5_Channel_{session}_{channel}";
    public static string StoreName(uint session, string channel)   => $"FFX_UE5_ChannelStore_{session}_{channel}";
}
