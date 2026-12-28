using System.Collections.Generic;
using System.Numerics;

using Fahrenheit.Atel;
using Fahrenheit.FFX;

namespace FfxUe5;

// Bot: Reads what the player can interact with in the room, which of it is in reach and what the player is at, from the
// field's script controller. In a battle of the room, whose scripts aren't the room's, it all stays as it was, with nothing in reach.
internal sealed unsafe class InteractionSource
{
    // Bot: By a script's address, which stays put while its room is in, and entry point.
    private readonly Dictionary<(nint Script, ushort Entry), TalkScript?> _scripts = [];
    private readonly Dictionary<(int Id, bool SellsGear, int PricePercent), ShopRecord> _shops = [];
    private readonly Dictionary<int, TreasureRecord> _treasures = [];
    private readonly HashSet<int> _usable = [];
    private readonly PlayerReach _reach = new();
    private readonly Conversation _conversation = new();

    // Bot: The room all of it is of, 0 while none is in.
    private int _room;

    // Bot: The percentage the talk of this count opened its shop at, null until it has.
    private int? _askedPercent;
    private uint _askedIn;

    public bool IsAtChest { get; private set; }

    // Bot: False when the things are to stay as they were.
    public bool TryRead(out InteractablesRecord things, out InteractablePlacesRecord places, out InteractionRecord now)
    {
        things = new([]);
        places = new([]);
        now    = new(InteractionRecord.None, _conversation.With, _conversation.Count);
        bool inBattle = FfxBattle.IsOn;
        if (inBattle && _room == FfxUiRooms.CurrentRoomId)
        {
            _scripts.Clear();
            return false;
        }

        _usable.Clear();
        AtelWorkerController* controller = Globals.Atel.current_controller;
        EnterRoom(!inBattle && RoomArrival.IsIn && controller != null ? *Globals.event_id : 0);
        if (_room == 0)
        {
            now = new(InteractionRecord.None, InteractionRecord.None, _conversation.Count);
            return true;
        }

        _conversation.Follow(controller);
        FollowPrices();
        IsAtChest = false;
        for (int id = 0; id < controller->runnable_script_count; id++)
        {
            AtelBasicWorker* worker = controller->worker(id);
            var thing = new Interactable(worker);

            // Bot: A script can switch its own thing off, or point it at another entry point, by the time it is done.
            bool active = id == _conversation.With || id == _conversation.JustLeft;
            if (!thing.IsOn && !active) continue;

            TalkScript? current = ScriptOf(worker, TalkScript.EntryFor(worker, TalkScript.TalkKind));
            if (current is not null) _usable.Add(id);
            TalkScript? told = active ? ScriptOf(worker, _conversation.Entry) : current ?? Emptied(controller, worker);
            if (told is not TalkScript script) continue;

            InteractableRecord described = Describe(controller, id, thing, script, active);
            IsAtChest |= active && described.Kind == FfxInteractableKind.Chest;
            things.Things.Add(described);
            places.Places.Add(thing.Middle);
        }

        int inReach = _conversation.With == InteractionRecord.None ? _reach.Find(controller) : InteractionRecord.None;
        now = new(_usable.Contains(inReach) ? inReach : InteractionRecord.None, _conversation.With, _conversation.Count);
        return true;
    }

    private void EnterRoom(int room)
    {
        if (room == _room) return;
        _room = room;
        _scripts.Clear();
        _conversation.Forget();
        IsAtChest = false;
    }

    private void FollowPrices()
    {
        if (_askedIn != _conversation.Count) _askedPercent = null;
        _askedIn = _conversation.Count;
        if (ShopPrices.AreAsked) _askedPercent = ShopPrices.PercentNow;
    }

    private TalkScript? ScriptOf(AtelBasicWorker* worker, ushort entry)
    {
        (nint, ushort) key = ((nint)worker->script_header, entry);
        if (!_scripts.TryGetValue(key, out TalkScript? script)) _scripts[key] = script = TalkScript.Read(worker, entry);
        return script;
    }

    // Bot: What an opened chest did: FFX points it at an empty entry point.
    private TalkScript? Emptied(AtelWorkerController* controller, AtelBasicWorker* worker)
    {
        TalkScript? script = ScriptOf(worker, TalkScript.OwnEntryFor(worker, TalkScript.TalkKind));
        return script?.HasGiven(controller) == true ? script : null;
    }

    private InteractableRecord Describe(AtelWorkerController* controller, int id, in Interactable thing, TalkScript script, bool active)
    {
        List<TreasureRecord> gives = [];
        foreach (int number in script.Treasures) gives.Add(TreasureOf(number));
        List<ShopRecord> shops = [];
        foreach (ShopOpening shop in script.Shops) shops.Add(ShopOf(shop, active));

        return new InteractableRecord(id, KindOf(script, thing.ActorSlot), script.HasGiven(controller), gives, shops);
    }

    private static FfxInteractableKind KindOf(TalkScript script, int slot)
    {
        if (script.OpensSave) return FfxInteractableKind.SaveSphere;
        if (script.Shops.Length > 0) return FfxInteractableKind.Shop;
        if (slot == InteractionRecord.None || IsObject(slot)) return script.Treasures.Length > 0 ? FfxInteractableKind.Chest : FfxInteractableKind.Object;
        return FfxInteractableKind.Person;
    }

    // Bot: FFX numbers its models by kind, the top digit: 5 is objects.
    private static bool IsObject(int slot)
    {
        ActorArray.TryReadEnabledModel(slot, out ushort model);
        return model >> 12 == 5;
    }

    // Bot: Prices a script works out are known only once it has, just before the shop opens.
    private ShopRecord ShopOf(in ShopOpening shop, bool active)
    {
        int percent = shop.PricePercent ?? (active ? _askedPercent : null) ?? ShopPrices.FullPercent;
        (int, bool, int) key = (shop.Id, shop.SellsGear, percent);
        if (!_shops.TryGetValue(key, out ShopRecord record)) _shops[key] = record = Shops.Read(shop.Id, shop.SellsGear, percent);
        return record;
    }

    private TreasureRecord TreasureOf(int number)
    {
        if (!_treasures.TryGetValue(number, out TreasureRecord record)) _treasures[number] = record = Treasures.Read(number);
        return record;
    }
}
