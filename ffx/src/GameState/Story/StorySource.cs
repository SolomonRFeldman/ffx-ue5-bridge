using System;

using Fahrenheit;
using Fahrenheit.FFX;

using SaveData = Fahrenheit.FFX.SaveData;

namespace FfxUe5;

// Bot: Reads the story from the save FFX keeps in memory. What it returns is good until the next read, as its lists are reused.
internal sealed unsafe class StorySource
{
    private const int PartyMembers    = 7;
    private const int CharactersLiked = 8;
    private const int Monsters        = 512;

    // Bot: celestials_obtained's bits: Wakka's comes before Auron's and Kimahri's (scripts luca0400, kino0000, kami0000).
    // The two powered fields go by character id (mcfr0100).
    private static readonly int[] CharacterOfObtainedBit = [0, 1, 4, 2, 3, 5, 6];

    private readonly CelestialWeapon[] _celestials = new CelestialWeapon[PartyMembers];
    private readonly int[]  _affection = new int[CharactersLiked];
    private readonly byte[] _captures  = new byte[Monsters];
    private readonly byte[] _save      = new byte[sizeof(SaveData)];

    public StoryRecord ReadStory()
    {
        SaveData* save = Globals.save_data;

        ReadCelestials(save);
        for (int id = 0; id < CharactersLiked; id++) _affection[id] = (int)save->affection[id];
        new ReadOnlySpan<byte>(&save->monsters_captured, Monsters).CopyTo(_captures);

        return new StoryRecord(
            save->story_progress,
            save->unlocked_primers,
            save->jecht_spheres.flags_spheres_seen,
            save->optional_aeons_unlocked,
            save->unlocked_airship_destinations,
            _celestials,
            _affection,
            _captures);
    }

    public SaveRecord ReadSave()
    {
        new ReadOnlySpan<byte>(Globals.save_data, _save.Length).CopyTo(_save);
        return new SaveRecord(_save);
    }

    private void ReadCelestials(SaveData* save)
    {
        for (int bit = 0; bit < PartyMembers; bit++)
        {
            int id = CharacterOfObtainedBit[bit];
            _celestials[id] =
                save->celestials_full_powered.get_bit(id) ? CelestialWeapon.FullyPowered :
                save->celestials_half_powered.get_bit(id) ? CelestialWeapon.HalfPowered :
                save->celestials_obtained.get_bit(bit)    ? CelestialWeapon.Found :
                                                            CelestialWeapon.NotFound;
        }
    }
}
