using System;
using System.IO.MemoryMappedFiles;
using System.Text;

using Fahrenheit;

namespace FfxUe5;

// Bot: Publishes scene identity, and whether a field script holds the player, over MMF.
internal sealed class SceneIdentityChannel
{
    public const string MmfName = "FFX_UE5_Scene";
    public const int    MmfSize = 1024;

    private const int OffVersion     = 0;
    private const int OffLevelLength = 4;
    private const int OffNameLength  = 6;
    private const int OffScriptTakeover = 8;
    private const int OffText        = 12;

    private readonly SharedMemoryChannel _channel = new();

    private uint          _version;
    private SceneIdentity _published;
    private bool          _has_published;

    public void Open(FhLogger logger)
        => _channel.Open(MmfName, MmfSize, MemoryMappedFileAccess.ReadWrite, logger);

    public void Publish(SceneIdentity identity)
    {
        if (!_channel.IsOpen) return;
        if (_has_published && identity == _published) return;

        _published     = identity;
        _has_published = true;

        byte[] level_bytes = Encoding.UTF8.GetBytes(identity.LevelName);
        byte[] name_bytes  = Encoding.UTF8.GetBytes(identity.DisplayName);
        int    available   = MmfSize - OffText;
        int    level_length = Math.Min(level_bytes.Length, available);
        int    name_length  = Math.Min(name_bytes.Length, available - level_length);

        _channel.WriteUInt32(OffVersion, ++_version);
        _channel.WriteInt16 (OffLevelLength, (short)level_length);
        _channel.WriteInt16 (OffNameLength, (short)name_length);
        _channel.WriteByte  (OffScriptTakeover, identity.ScriptTakeover ? (byte)1 : (byte)0);
        if (level_length > 0) _channel.WriteBytes(OffText, level_bytes, level_length);
        if (name_length  > 0) _channel.WriteBytes(OffText + level_length, name_bytes, name_length);
        _channel.WriteUInt32(OffVersion, ++_version);
    }
}
