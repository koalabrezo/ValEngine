using CUE4Parse.UE4.Assets.Exports;
using CUE4Parse.UE4.Assets.Objects;
using CUE4Parse.UE4.Objects.UObject;

// Knives that are two weapons in one: each form has its own model or grip, poses and actions. Nocturnum and Naru-Kami change in the
// middle of the inspection; Holoflare and Protocol change on every swing, at a notify of the montage. Each form becomes a file:
// name.weapon, the one the knife is born with, and name~form.weapon.
sealed partial class Weapon {
    public const string FormSuffix = "~form";
    public bool SecondForm;
    bool altPoses;  // this form takes its poses from the skin's second list (bUsingCharacterAlternateAnims)
    string? arrival;  // what the weapon plays when the inspection of the other form turns it into this one
    bool reshapes;
    readonly List<(string Action, float At)> turns = [];

    static bool HasForms(List<UObject> skinPack) => Stats.Value(skinPack, "Staff FXC Map") is UScriptMap
        || Stats.Value(skinPack, "AssassinEffectOverride") is UScriptMap;

    // Puts this form's effects over the skin's, and gives its model and animation program.
    void TakeForm(List<UObject> skinPack, List<UObject> ofColor, Dictionary<string, string> effects, ref string mesh, ref string? graph) {
        void Over(object? map) {
            if (map is not UScriptMap m) return;
            foreach (var (k, v) in m.Properties)
                if (Stats.Package(v?.GenericValue) is {} where)
                    effects[Brief((k.GenericValue is FSoftObjectPath fs ? fs.AssetPathName.Text : k.GenericValue?.ToString() ?? "").Split('.')[0])]
                        = where;
        }
        var color = ofColor.Count > 0 ? Stats.Inheritance(ofColor[0]) : [];
        if (Stats.Value(skinPack, "Staff FXC Map") is UScriptMap) {
            reshapes = true;
            altPoses = SecondForm;
            turns.Add((Names.Inspect, Stats.Num(skinPack, SecondForm ? "Knife_Inspect_Timer" : "Staff_Inspect_Timer",
                Stats.Num(skinPack, SecondForm ? "knife_inspect_timer" : "staff_inspect_timer", 0))));
            if (SecondForm) {
                mesh = Stats.Package(Stats.Value(skinPack, "Knife 1P Mesh")) ?? mesh;
                graph = Stats.Package(Stats.Value(skinPack, "Knife Anim Graph")) ?? graph;
            } else arrival = Stats.Package(Stats.Value(skinPack, "Staff Anim"));
            Over(Stats.Value(skinPack, SecondForm ? "Knife FXC Map" : "Staff FXC Map"));
            // The color only lists the first form's effects; the second's follow the same names with the color at the end.
            if (ofColor.Count > 0 && ofColor[0].Name.Split('_') is var parts && parts.LastOrDefault(p => p.Length == 2 && p[0] is 'v' or 'V') is {} v)
                foreach (var (k, f) in effects.ToArray())
                    if (AssetNames.Find(game, $"{Brief(f)}_{v}") is {} own)
                        effects[k] = "/Game" + own["ShooterGame/Content".Length..^7];
            return;
        }
        // Holoflare is born in the grip of the second list; Protocol in the first.
        var bornAlt = Stats.Num(skinPack, "Is Assassin?", 0) != 0;
        altPoses = bornAlt != SecondForm;
        if (altPoses) {
            Over(Stats.Value(skinPack, "AssassinEffectOverride"));
            foreach (var o in Enumerable.Reverse(color)) Over(Stats.Value([o], "Chroma Assassin Effect Override"));
        } else {
            Over(Stats.Value(skinPack, "TacticalEffectOverrride") ?? Stats.Value(skinPack, "Tactical Effect Override"));
            foreach (var o in Enumerable.Reverse(color)) Over(Stats.Value([o], "EffectContainerOverrides"));
        }
    }

    // The notify that changes the form, on the arms' montage of a swing.
    void ReadTurn(string name, string montage, float pace) {
        if (reshapes || !name.StartsWith(Names.AttackPrefix) || !game.TryLoadPackage(montage, out var pac) || Montage(pac) is not {} mo) return;
        foreach (var n in mo.GetOrDefault<FStructFallback[]>("Notifies", []))
            if (n.GetOrDefault<FPackageIndex>("Notify")?.Load() is {} a && a.ExportType is "Melee_SeaOfStars_Notify_C" or "Melee_Protocol_Notify_C") {
                turns.Add((name, n.GetOrDefault<float>("LinkValue") / pace));
                return;
            }
    }

    void WriteForm(BinaryWriter w) {
        w.Write(turns.Count);
        foreach (var (a, t) in turns) {
            Text(w, a);
            w.Write(t);
            Log.Step("Form change", $"{a} at {t:0.00} s");
        }
        w.Write(reshapes ? 1 : 0);
        w.Write(lives.Count);
        foreach (var (a, t) in lives) {
            Text(w, a);
            w.Write(t);
        }
    }

    // How long the effect of each knife action lives, counted from its start; zero lasts until something interrupts it.
    readonly List<(string Action, float Life)> lives = [];
}
