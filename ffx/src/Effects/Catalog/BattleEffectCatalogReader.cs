using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Runtime.InteropServices;
using System.Text.RegularExpressions;

namespace FfxUe5;

// Bot: Builds the battle effect catalog from what FFX has on disk and in memory: every model's engine roles, the
// party's weapon looks, the aeons' models and every monster's model with the numbers of their effect data, what
// each monster's and encounter's battle script plays, and battle common's numbers.
internal static unsafe partial class BattleEffectCatalogReader
{
    private const ushort WeaponModelKind = 0x4000;
    private const int    PartyModelKind   = 0;
    private const int    MonsterModelKind = 1;
    private const int    AeonModelKind    = 3;
    // Bot: Own effect numbers always play from group 0 (FUN_007fd7f0).
    private const int    OwnGroup         = 0;
    // Bot: A battle/wep file starts with its section count and offsets; the second is its effect data, 0 for
    // looks with none (armour, spare looks).
    private const int    WeaponEffectDataOffset = 8;
    private const int    HitProperty     = 170;
    private const int    DeathProperty   = 226;
    // Bot: FUN_0079c110 starts every battle character's hit (chr+0xE0E, property 170) at 8.
    private const int    DefaultHit      = 8;
    private const string WeaponGroupOther = "Other weapons";
    private const string AeonGroup        = "Aeons";
    private const string MonsterGroup     = "Monsters";

    // Bot: Bound effects 4-7 play on every model (op_et_bindeff_all); a monster plays 4 while it lives.
    private static readonly int[] BoundEffects = [4, 5, 6, 7];
    private const int GlowEffect = 4;

    [GeneratedRegex(@"/battle/wep/w(\d+)\.bin$", RegexOptions.IgnoreCase)]
    private static partial Regex WeaponFile();

    [GeneratedRegex(@"/battle/mon/_m(\d+)/m\d+\.bin$", RegexOptions.IgnoreCase)]
    private static partial Regex MonsterFile();

    public static BattleEffectCatalog Read()
    {
        List<string> files = CdFileNames.All();
        var unresolved = new List<string>();
        var models = new Dictionary<ushort, CatalogModel>();
        var programs = new Dictionary<ushort, List<EffectProgram>>();

        List<SummonedCharacter> summoned = SummonedCharacterReader.Read();
        AddWeapons(models, programs, WeaponModels(files, summoned.Select(c => c.EffectFile).ToHashSet(StringComparer.OrdinalIgnoreCase)), unresolved);
        AddSummoned(models, programs, summoned, unresolved);
        SortedDictionary<int, SortedSet<string>> common = BattleCommonEffectNames.Read();
        AddMonsters(models, programs, common, MonsterFiles(files), unresolved);
        foreach (Encounter encounter in EncounterReader.Read(files)) AddEncounter(models, programs, common, encounter, unresolved);
        SortedSet<int> commonPerTarget = AddBattleCommonData(common, unresolved);

        return new BattleEffectCatalog(
            EveryModel(),
            models.Values.OrderBy(m => m.Group, StringComparer.Ordinal).ThenBy(m => m.ModelId).ToList(),
            common.Select(c => new CatalogCommonEffect(c.Key, c.Value, commonPerTarget.Contains(c.Key))).ToList(),
            unresolved.Distinct().ToList());
    }

    private static List<CatalogEffect> EveryModel()
    {
        var effects = new List<CatalogEffect>
        {
            Engine(BattleEffectRole.Hit, 0, "Hit: what an attack plays on its target; 8 unless the attacker's battle script sets another"),
            Engine(BattleEffectRole.Trail, 0, "Trail: a weapon's swing"),
        };
        foreach (int bound in BoundEffects)
            effects.Add(Engine(BattleEffectRole.Number, bound, bound == GlowEffect ? $"Bound effect {bound}: a monster's glow while it lives" : $"Bound effect {bound}"));
        return effects;
    }

    private static CatalogEffect Engine(BattleEffectRole role, int effNo, string name) =>
        new(role, effNo, CatalogOrigin.Engine, name, new SortedSet<string>(StringComparer.Ordinal));

    // Bot: battle/wep also holds battle characters 7-17's files (CD module 0x2B); those are not weapon looks.
    private static Dictionary<ushort, string> WeaponModels(List<string> files, IReadOnlySet<string> summonedFiles)
    {
        var weapons = new Dictionary<ushort, string>();
        foreach (string file in files)
        {
            Match match = WeaponFile().Match(file);
            if (match.Success && !summonedFiles.Contains(file) && HasEffectData(file)) weapons[(ushort)(WeaponModelKind | int.Parse(match.Groups[1].Value))] = file;
        }
        return weapons;
    }

    private static bool HasEffectData(string weaponFile)
    {
        byte* data = CdFiles.Read(weaponFile, out int length);
        if (data == null) return false;
        try
        {
            return length >= WeaponEffectDataOffset + sizeof(int) && *(int*)(data + WeaponEffectDataOffset) != 0;
        }
        finally
        {
            NativeMemory.AlignedFree(data);
        }
    }

    private static Dictionary<int, string> MonsterFiles(List<string> files)
    {
        var monsters = new Dictionary<int, string>();
        foreach (string file in files)
        {
            Match match = MonsterFile().Match(file);
            if (match.Success) monsters[int.Parse(match.Groups[1].Value)] = file;
        }
        return monsters;
    }

    private static void AddWeapons(Dictionary<ushort, CatalogModel> models, Dictionary<ushort, List<EffectProgram>> programs,
                                   Dictionary<ushort, string> weaponFiles, List<string> unresolved)
    {
        Dictionary<ushort, WeaponLook> looks = WeaponLookReader.Read(weaponFiles.Keys.ToHashSet());
        foreach ((ushort modelId, string file) in weaponFiles)
        {
            WeaponLook? look = looks.GetValueOrDefault(modelId);
            var model = new CatalogModel(modelId, look?.Owner ?? WeaponGroupOther, look?.Names ?? new SortedSet<string>(StringComparer.Ordinal), []);
            models[modelId] = model;
            programs[modelId] = AddEffectData(model, () => ModelEffectDataReader.OfWeaponFile(file) ?? [], unresolved);
        }
    }

    // Bot: Seymour's effects are keyed by his equipped weapon's model like the party's; each aeon's by its own model.
    private static void AddSummoned(Dictionary<ushort, CatalogModel> models, Dictionary<ushort, List<EffectProgram>> programs,
                                    List<SummonedCharacter> summoned, List<string> unresolved)
    {
        HashSet<ushort> aeonModels = ModelFileTable.ModelIds(AeonModelKind).ToHashSet();
        if (aeonModels.Count == 0) throw new InvalidOperationException("FFX has not loaded its aeon model list");

        foreach (SummonedCharacter character in summoned)
        {
            string who = $"chr {character.Chr} {character.Name}";
            int kind = character.ModelId >> 12;
            if (kind == PartyModelKind)
            {
                if (ReadWeaponFile(character.EffectFile, who, unresolved) is { Count: > 0 })
                    unresolved.Add($"{who}: plays {character.EffectFile}'s effect data, but the mod keys its effects by its equipped weapon's model, which the catalog does not know");
                continue;
            }
            if (kind != AeonModelKind || !aeonModels.Contains(character.ModelId))
            {
                unresolved.Add($"{who}: FFX gives it model {Describe(character.ModelId)}, which is not one of its aeon models");
                continue;
            }

            var model = new CatalogModel(character.ModelId, AeonGroup, new SortedSet<string>(StringComparer.Ordinal) { character.Name }, []);
            models[character.ModelId] = model;
            programs[character.ModelId] = AddEffectData(model, () => ModelEffectDataReader.OfWeaponFile(character.EffectFile) ?? ModelEffectDataReader.OfModel(character.ModelId), unresolved);
        }
    }

    private static List<EffectProgram>? ReadWeaponFile(string path, string who, List<string> unresolved)
    {
        try
        {
            return ModelEffectDataReader.OfWeaponFile(path);
        }
        catch (InvalidDataException e)
        {
            unresolved.Add($"{who}: {path}'s effect data cannot be read: {e.Message}");
            return null;
        }
    }

    private static void AddMonsters(Dictionary<ushort, CatalogModel> models, Dictionary<ushort, List<EffectProgram>> programs,
                                    SortedDictionary<int, SortedSet<string>> common, Dictionary<int, string> files, List<string> unresolved)
    {
        HashSet<ushort> monsterModels = ModelFileTable.ModelIds(MonsterModelKind).ToHashSet();
        if (monsterModels.Count == 0) throw new InvalidOperationException("FFX has not loaded its monster model list");

        foreach (Monster monster in MonsterReader.Read(files))
        {
            // Bot: The monster tables end in unnamed slots with no battle/mon file; they are not monsters.
            if (!monster.ScriptReadable && monster.Name.Length == 0) continue;

            string who = $"m{monster.Index:D3} {monster.Name}";
            if (!monster.ScriptReadable) unresolved.Add($"{who}: no battle/mon file, or its script chunk does not fit it");
            if (!monsterModels.Contains(monster.ModelId))
            {
                unresolved.Add($"{who}: FFX has no model {Describe(monster.ModelId)} (its stats name 0x{monster.StatsModelId:X4}), so where its effects play from is unknown");
                continue;
            }

            if (!models.TryGetValue(monster.ModelId, out CatalogModel? model))
            {
                models[monster.ModelId] = model = new CatalogModel(monster.ModelId, MonsterGroup, new SortedSet<string>(StringComparer.Ordinal), []);
                programs[monster.ModelId] = AddEffectData(model, () => ModelEffectDataReader.OfModel(monster.ModelId), unresolved);
            }
            if (monster.Name.Length > 0) model.Names.Add(monster.Name);

            SortedSet<string> attacks = MonsterAttacks.LandingHit(monster.ScriptCalls);
            string hitBy = attacks.Count == 0 ? who : $"{who} ({string.Join(", ", attacks)})";
            foreach (AtelEffectCall call in monster.ScriptCalls)
                AddScriptCall(model, programs[monster.ModelId], common, call, who, hitBy, unresolved);
            if (attacks.Count > 0 && !monster.ScriptCalls.Exists(c => c.Kind == AtelEffectCallKind.SetProperty && c.Args[1] == HitProperty))
                AddDefaultHit(model, programs[monster.ModelId], who, hitBy, unresolved);
            if (monster.ScriptCalls.Exists(c => c.Kind == AtelEffectCallKind.UseCommand && c.Args[^1] is null))
                unresolved.Add($"{who}: its battle script uses a computed command, so its attacks may be missing from its hit");
        }
    }

    private static void AddDefaultHit(CatalogModel model, List<EffectProgram> programs, string who, string hitBy, List<string> unresolved)
    {
        if (DefaultHit < programs.Count) AddPlayed(model, BattleEffectRole.Hit, DefaultHit, CatalogOrigin.DefaultHit, "Its hit: its battle script sets no other", hitBy);
        else unresolved.Add($"{who}: its attacks land effNo {DefaultHit}, but {Describe(model.ModelId)}'s effect data has {programs.Count} numbers");
    }

    // Bot: Every number of the model's effect data whose program does something; a number that shares a lower
    // number's program says so.
    private static List<EffectProgram> AddEffectData(CatalogModel model, Func<List<EffectProgram>> read, List<string> unresolved)
    {
        List<EffectProgram> programs;
        try
        {
            programs = read();
        }
        catch (InvalidDataException e)
        {
            unresolved.Add($"{Describe(model.ModelId)}: its effect data cannot be read: {e.Message}");
            return [];
        }

        var firstByStart = new Dictionary<int, int>();
        foreach (EffectProgram program in programs)
        {
            if (program.EndsAtOnce) continue;
            if (program.DrawsPerTarget) model.DrawsPerTarget.Add(program.EffNo);
            if (!firstByStart.TryGetValue(program.Start, out int first)) firstByStart[program.Start] = first = program.EffNo;
            string name = first == program.EffNo ? "In its effect data" : $"In its effect data, the same program as effNo {first}";
            model.Effects.Add(new CatalogEffect(BattleEffectRole.Number, program.EffNo, CatalogOrigin.EffectData, name, new SortedSet<string>(StringComparer.Ordinal)));
        }
        return programs;
    }

    private static void AddScriptCall(CatalogModel model, List<EffectProgram> programs, SortedDictionary<int, SortedSet<string>> common,
                                      AtelEffectCall call, string who, string hitBy, List<string> unresolved)
    {
        switch (call.Kind)
        {
            case AtelEffectCallKind.OwnEffect when call.Args[^1] is int effNo:
                if (effNo < programs.Count) AddPlayed(model, BattleEffectRole.Number, effNo, CatalogOrigin.Script, "Played by its battle script", who);
                else unresolved.Add($"{who}: its battle script plays effNo {effNo}, but {Describe(model.ModelId)}'s effect data has {programs.Count} numbers");
                break;
            case AtelEffectCallKind.TargetEffect:
                unresolved.Add($"{who}: call 0x{call.CallId:X4} plays an effect of another character's effect data");
                break;
            case AtelEffectCallKind.CommonEffect when call.Args[^1] is int effNo:
                AddName(common, effNo, $"Played by {who}'s battle script");
                break;
            case AtelEffectCallKind.SetProperty when call.Args[1] == HitProperty:
                if (call.Args[2] is not int hit) unresolved.Add($"{who}: call 0x{call.CallId:X4} sets its hit to a computed number");
                else if (hit < programs.Count) AddPlayed(model, BattleEffectRole.Hit, hit, CatalogOrigin.HitOverride, "Its hit, set by its battle script", hitBy);
                else unresolved.Add($"{who}: its battle script sets its hit to effNo {hit}, but {Describe(model.ModelId)}'s effect data has {programs.Count} numbers");
                break;
            case AtelEffectCallKind.SetProperty when call.Args[1] == DeathProperty:
                if (call.Args[2] is int death) AddName(common, death, $"Death of {who}, set by its battle script");
                else unresolved.Add($"{who}: call 0x{call.CallId:X4} sets its death to a computed number");
                break;
            case AtelEffectCallKind.SetProperty:
            case AtelEffectCallKind.UseCommand:
                break;
            default:
                unresolved.Add($"{who}: call 0x{call.CallId:X4} plays a computed effect number");
                break;
        }
    }

    // Bot: An encounter's script plays effects on its monsters, by their battle character (0x14-0x1B) or monster id.
    private static void AddEncounter(Dictionary<ushort, CatalogModel> models, Dictionary<ushort, List<EffectProgram>> programs,
                                     SortedDictionary<int, SortedSet<string>> common, Encounter encounter, List<string> unresolved)
    {
        string who = $"battle {encounter.Name}";
        if (!encounter.ScriptReadable) unresolved.Add($"{who}: its script chunk does not fit its file");

        foreach (AtelEffectCall call in encounter.ScriptCalls)
        {
            switch (call.Kind)
            {
                case AtelEffectCallKind.TargetEffect when call.Args is [int target, int group, int effNo]:
                    AddEncounterPlay(models, programs, encounter, target, group, effNo, who, unresolved);
                    break;
                case AtelEffectCallKind.CommonEffect when call.Args[^1] is int effNo:
                    AddName(common, effNo, $"Played by {who}'s script");
                    break;
                case AtelEffectCallKind.OwnEffect:
                    unresolved.Add($"{who}: call 0x{call.CallId:X4} plays an effect of whichever character runs that part of its script");
                    break;
                case AtelEffectCallKind.SetProperty when call.Args[1] is HitProperty or DeathProperty:
                    unresolved.Add($"{who}: call 0x{call.CallId:X4} sets a character's {(call.Args[1] == HitProperty ? "hit" : "death")}, which the catalog does not read from encounters");
                    break;
                case AtelEffectCallKind.SetProperty:
                case AtelEffectCallKind.UseCommand:
                    break;
                default:
                    unresolved.Add($"{who}: call 0x{call.CallId:X4} plays a computed effect number or on a computed character");
                    break;
            }
        }
    }

    private static void AddEncounterPlay(Dictionary<ushort, CatalogModel> models, Dictionary<ushort, List<EffectProgram>> programs,
                                         Encounter encounter, int target, int group, int effNo, string who, List<string> unresolved)
    {
        ushort? monster = target >> 12 == MonsterModelKind ? (ushort)target : encounter.MonsterAtChr(target);
        if (monster is not ushort modelId)
        {
            unresolved.Add($"{who}: its script plays effNo {effNo} on character {target}, which is not one of its monsters");
            return;
        }
        if (group != OwnGroup || !models.TryGetValue(modelId, out CatalogModel? model))
        {
            unresolved.Add($"{who}: its script plays group {group} effNo {effNo} of {Describe(modelId)}, which the catalog does not have");
            return;
        }
        if (effNo < programs[modelId].Count) AddPlayed(model, BattleEffectRole.Number, effNo, CatalogOrigin.EncounterScript, "Played by an encounter's battle script", who);
        else unresolved.Add($"{who}: its script plays effNo {effNo} of {Describe(modelId)}, whose effect data has {programs[modelId].Count} numbers");
    }

    private static void AddPlayed(CatalogModel model, BattleEffectRole role, int effNo, CatalogOrigin origin, string name, string who)
    {
        CatalogEffect? effect = model.Effects.Find(e => e.Role == role && e.EffNo == effNo && e.Origin == origin);
        if (effect == null) model.Effects.Add(effect = new CatalogEffect(role, effNo, origin, name, new SortedSet<string>(StringComparer.Ordinal)));
        effect.PlayedBy.Add(who);
    }

    // Bot: Battle common's numbers that do something and nothing else names; returns those that draw a copy per target.
    private static SortedSet<int> AddBattleCommonData(SortedDictionary<int, SortedSet<string>> common, List<string> unresolved)
    {
        List<EffectProgram> programs;
        try
        {
            programs = ModelEffectDataReader.OfBattleCommon();
        }
        catch (InvalidDataException e)
        {
            unresolved.Add($"battle common: its effect data cannot be read: {e.Message}");
            return [];
        }
        if (programs.Count == 0) unresolved.Add("battle common: its effect file has no numbers");

        foreach (EffectProgram program in programs)
            if (!program.EndsAtOnce && !common.ContainsKey(program.EffNo)) AddName(common, program.EffNo, "In battle common's effect data");
        return new SortedSet<int>(programs.Where(p => p.DrawsPerTarget).Select(p => p.EffNo));
    }

    private static string Describe(ushort modelId) => ModelPath.ToPath(modelId, out string path) ? path : $"model 0x{modelId:X4}";

    private static void AddName(SortedDictionary<int, SortedSet<string>> common, int effNo, string name)
    {
        if (!common.TryGetValue(effNo, out SortedSet<string>? names)) common[effNo] = names = new SortedSet<string>(StringComparer.Ordinal);
        names.Add(name);
    }
}
