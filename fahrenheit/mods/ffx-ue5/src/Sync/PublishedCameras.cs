namespace FfxUe5;

// Bot: Proof of concept. The cameras handed to UE5 for the last few frameIds, so a Present that lands after the next
// step's update still finds the camera published for its own frame.
internal sealed class PublishedCameras
{
    private const int Capacity = 4;

    private static readonly EarlyCameraSample None = new(null, false, false);

    private readonly uint[] _frameIds = new uint[Capacity];
    private readonly EarlyCameraSample[] _cameras = new EarlyCameraSample[Capacity];
    private readonly object _lock = new();

    // Bot: Game thread, at PostUpdate.
    public void Put(uint frameId, EarlyCameraSample camera)
    {
        lock (_lock)
        {
            _frameIds[frameId % Capacity] = frameId;
            _cameras[frameId % Capacity] = camera;
        }
    }

    // Bot: Render thread, at Present.
    public EarlyCameraSample Find(uint frameId)
    {
        lock (_lock)
        {
            return _frameIds[frameId % Capacity] == frameId ? _cameras[frameId % Capacity] ?? None : None;
        }
    }
}
