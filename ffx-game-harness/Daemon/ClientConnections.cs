using System.Collections.Generic;

namespace FfxGameHarness;

// Bot: How many pipes each named client has open. A lease lasts while its holder has one: its MCP server's standing
// connection, or a call still running after that went.
internal sealed class ClientConnections
{
    private readonly object                  _lock   = new();
    private readonly Dictionary<string, int> _counts = new();

    public void Open(string client)
    {
        lock (_lock) _counts[client] = _counts.GetValueOrDefault(client) + 1;
    }

    // Bot: True when it was the client's last connection.
    public bool Close(string client)
    {
        lock (_lock)
        {
            int left = _counts.GetValueOrDefault(client) - 1;
            if (left > 0)
            {
                _counts[client] = left;
                return false;
            }
            _counts.Remove(client);
            return true;
        }
    }

    public bool IsConnected(string client)
    {
        lock (_lock) return _counts.ContainsKey(client);
    }
}
