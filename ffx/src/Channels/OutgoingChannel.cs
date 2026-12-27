namespace FfxUe5;

// Bot: One channel FFX sends. What it is given waits until Flush.
internal interface IOutgoingChannel
{
    // Bot: Game thread, once every mod has run its part of the update. Send is the number of this send.
    void Flush(uint send);
}
