using System.Numerics;
using CUE4Parse.UE4.Assets.Exports.Animation;
using CUE4Parse.UE4.Assets.Objects;
using CUE4Parse.UE4.Objects.Core.Math;
using CUE4Parse.UE4.Objects.UObject;

// The weapons as others see them in the hands of a character: the model and its pieces, how it is held, shot and reloaded, and its sound.
// Everything comes from the main file of each weapon, which often borrows from another (the Bandit is held as the Ghost).
sealed partial class Weapon {
    // Paints: the ones for third person. Loops: part of the reload that repeats for each bullet, zero without it.
    sealed record BotGun(string Name, string Mesh, string[] Paints, string? Magazine, List<BotPiece> Pieces,
        List<(string Name, string Path)> Clips, (string? Reload, string? Fire) Own, (float From, float Until) Loops, bool Silenced, string Sound);
    sealed record BotPiece(string Socket, float Scale, string Mesh, string[] Paints);

    static readonly (string Name, float X, float Y)[] Ways =
        [("N", 0, 1), ("NE", 1, 1), ("E", 1, 0), ("SE", 1, -1), ("S", 0, -1), ("SW", -1, -1), ("W", -1, 0), ("NW", -1, 1)];

    static bool OfShot(string x) => (x.Contains("/Events_Guns_Firing/") || x.Contains("/Abilities/") && x.EndsWith("_Fire"))
        && Brief(x).StartsWith("Play_");  // the guns of an ability keep theirs with it

    BotGun ReadBotGun(string name) {
        var its = new Weapon(game, name);
        var mesh = Stats.Component(its.category, "Magazine_1P");
        var seen = its.category.SelectMany(o => Stats.Inheritance(o.Owner?.GetExports().FirstOrDefault(e => e.Name == "WeaponMesh3P"))).ToList();
        var model = Stats.Package(Stats.Value(seen, "SkeletalMesh")) ?? throw new InvalidDataException("no third person model: " + name);
        var clips = new List<(string, string)>();
        foreach (var (field, pre) in new[] { ("CharacterAnimsUpperBody3P", name), ("CharacterAnimsAltModeUpperBody3P", name + "Zoomed") }) {
            string? Of(string key) => Stats.Animation(its.category, field, key, "UpperBody3P");
            void Add(string mine, string? path) { if (path != null) clips.Add((pre + mine, path)); }
            Add("IdlePose_UB", Of("IdleBase"));
            Add("CrouchPose_UB", Of("Crouch"));
            Around(clips, Of("IdleAim"), pre + "Aim", "_UB", 89, true);
            Around(clips, Of("CrouchAim"), pre + "CrouchAim", "_UB", 89, true);
            // walking and running, at the speeds the common clips have
            Around(clips, Of("Run"), pre + "WalkAdd", "_UB", 371);
            Around(clips, Of("Run"), pre + "RunAdd", "_UB", 590);
            Around(clips, Of("CrouchWalk"), pre + "CrouchWalkAdd", "_UB", 135);
        }
        string? Legs(string key) => Stats.Animation(its.category, "CharacterAnimsLowerBody3P", key, "LowerBody3P") is {} p && !p.StartsWith(Tp) ? p : null;
        foreach (var (mine, key) in new[] { ("Idle_LB", "Idle"), ("CrouchIdle_LB", "Crouch") })
            if (Legs(key) is {} p) clips.Add((name + mine, p));
        Around(clips, Legs("IdleAim"), name + "Aim", "_LB", 89);
        Around(clips, Legs("CrouchAim"), name + "CrouchAim", "_LB", 89);
        Around(clips, Legs("Run"), name + "Walk", "_LB", 371);
        Around(clips, Legs("Run"), name + "Run", "_LB", 590);
        Around(clips, Legs("CrouchWalk"), name + "CrouchWalk", "_LB", 135);
        foreach (var (mine, key) in new[] { ("TurnE90_LB", "TurnRight"), ("TurnW90_LB", "TurnLeft"), ("CrouchTurnE90_LB", "CrouchTurnRight"),
            ("CrouchTurnW90_LB", "CrouchTurnLeft") })
            if (Samples(Legs(key)).OrderBy(s => MathF.Abs(s.X - 60)).FirstOrDefault().Path is {} p) clips.Add((name + mine, p));

        string? fire = null, reload = null, ownFire = null, ownReload = null, sound = null;
        var loops = (From: 0f, Until: 0f);
        foreach (var (action, fxc) in its.Actions()) {
            if (action is not (Names.Shoot or Names.ShootAiming or Names.Reload)) continue;
            var (body, gun) = (Played3P(fxc, true), Played3P(fxc, false));
            var clip = body == null ? null : UpperOf(body);
            if (action == Names.Shoot) {
                (fire, ownFire) = (clip, gun == null ? null : UpperOf(gun));
                sound = its.Climb(fxc, OfShot) is {} heard ? Brief(heard) : null;
            } else if (action == Names.ShootAiming) {
                if (clip != null) clips.Add((name + "ZoomedFireAdd", clip));
            } else {
                (reload, ownReload) = (clip, gun == null ? null : UpperOf(gun));
                if (body != null) loops = LoopOf(body);
            }
        }
        if (fire != null) {
            clips.Add((name + "FireAdd", fire));
            if (!clips.Any(c => c.Item1 == name + "ZoomedFireAdd")) clips.Add((name + "ZoomedFireAdd", fire));
        }
        if (reload != null) clips.Add((name + "Reload_UB", reload));

        var pieces = new List<BotPiece>();
        var silenced = false;
        foreach (var piece in Stats.Packages(Stats.Value([Stats.Standard(game, its.list)], "ForcedAttachments"))) {
            if (piece == "" || Stats.Package(Stats.Value(Stats.Inheritance(Stats.Standard(game, piece)), "Attachment")) is not {} holder) continue;
            var c = Stats.Inheritance(Stats.Standard(game, holder));
            var sight = Stats.Package(First(c, "3pReflexMesh"));
            if ((sight ?? Stats.Package(First(c, "3p Mesh"))) is not {} at) {
                Log.Step("Notice", $"{name}: piece without third person model: {holder}");
                continue;
            }
            float Times(string field, float lacking) => (Stats.Value(c, field) as FScriptStruct)?.StructType is FVector v ? (float)v.X : lacking;
            silenced |= sight == null;
            pieces.Add(new((Stats.Value(c, "SocketName") as FName?)?.Text ?? (sight != null ? "Reflex" : "Barrel"),
                sight != null ? 1 : Times(name == "Spectre" ? "MP5 Scale" : name == "Phantom" ? "Carbine Scale" : "Scale", Times("Scale", 1)), at,
                [.. Stats.Packages(First(c, "3pMaterialOverrides", "3p MaterialOverrides"))]));
        }
        Log.Step("Weapon of the bots", $"{name}: {clips.Count} clips, pieces {string.Join(' ', pieces.Select(p => Brief(p.Mesh) + "@" + p.Socket))}, "
            + $"fire {Brief(fire ?? "-")} {Brief(ownFire ?? "-")}, reload {Brief(reload ?? "-")} {Brief(ownReload ?? "-")} {loops}, sound {sound}");
        return new(name, model, [.. Stats.Packages(Stats.Value(seen, "OverrideMaterials"))], Stats.Package(Stats.Value(mesh, "StaticMesh")),
            pieces, clips, (ownReload, ownFire), loops, silenced, sound ?? throw new InvalidDataException("no shot sound: " + name));
    }

    // Name, model, magazine with the paint of the weapon, pieces, its own animations (reload and shot), loop of the reload, silencer.
    void WriteBotGun(BinaryWriter w, BotGun g) {
        var m = Open(g.Mesh);
        Text(w, g.Name);
        Write(w, m, g.Paints);
        WriteMagazine(w, g.Magazine, g.Paints.Take(1).ToArray());
        w.Write(g.Pieces.Count);
        foreach (var p in g.Pieces) {
            if (!m.Bones.Contains(p.Socket)) Log.Step("Notice", $"{g.Name}: no bone {p.Socket}");
            Text(w, p.Socket);
            w.Write(p.Scale);
            WriteMagazine(w, p.Mesh, p.Paints);
        }
        foreach (var path in new[] { g.Own.Reload, g.Own.Fire }) {
            w.Write(path == null ? 0 : 1);
            if (path != null) WriteClip(w, SequenceAt(path), [m]);
        }
        w.Write(g.Loops.From);
        w.Write(g.Loops.Until);
        w.Write(g.Silenced ? 1 : 0);
    }

    // What a blend space holds: each animation and its place in it.
    IEnumerable<(string Path, float X, float Y)> Samples(string? space) {
        if (space == null) yield break;
        foreach (var s in game.LoadPackage(space).GetExports().First(e => e.Properties.Any(p => p.Name.Text == "SampleData"))
            .GetOrDefault<FStructFallback[]>("SampleData", [])) {
            var v = s.GetOrDefault<FVector>("SampleValue");
            if (Stats.Package(s.GetOrDefault<FPackageIndex>("Animation")) is {} p) yield return (p, (float)v.X, (float)v.Y);
        }
    }

    // The animation of each of the eight ways, the closest to a distance from the middle; and the one in the middle, if it does anything.
    void Around(List<(string, string)> clips, string? space, string pre, string end, float away, bool middle = false) {
        var all = Samples(space).ToArray();
        foreach (var (way, x, y) in Ways) {
            var n = MathF.Sqrt(x * x + y * y);
            var fits = all.Where(s => MathF.Sqrt(s.X * s.X + s.Y * s.Y) is var l && l > 1 && (s.X * x + s.Y * y) / (l * n) > .98f)
                .OrderBy(s => MathF.Abs(MathF.Max(MathF.Abs(s.X), MathF.Abs(s.Y)) * (away > 89 ? n : 1) - away)).FirstOrDefault();
            if (fits.Path != null) clips.Add((pre + way + end, fits.Path));
        }
        if (middle && all.FirstOrDefault(s => s.X == 0 && s.Y == 0).Path is {} c && !c.Contains("nullAdd")) clips.Add((pre + "C" + end, c));
    }

    // The montage an effect plays on the character, or on the weapon in its hands, for who sees it from outside.
    string? Played3P(string fxc, bool body) {
        foreach (var o in Stats.Inheritance(Stats.Standard(game, fxc)))
            foreach (var e in o.Owner?.GetExports() ?? [])
                if (e.ExportType.StartsWith("Comp_FXC_PlayAnimation_") && e.ExportType.Contains("ShooterCharacter") == body
                    && Stats.Package(Stats.Value([e], "3P_Animation")) is {} mo && game.TryLoadPackage(mo, out _))
                    return mo;
        return null;
    }

    string? UpperOf(string montage) {
        var tracks = Montage(game.LoadPackage(montage))?.GetOrDefault<FStructFallback[]>("SlotAnimTracks", []) ?? [];
        var track = tracks.FirstOrDefault(t => t.GetOrDefault<FName>("SlotName").Text.Contains("Upper")) ?? tracks.FirstOrDefault();
        return Stats.Package(track?.GetOrDefault<FStructFallback>("AnimTrack")?.GetOrDefault<FStructFallback[]>("AnimSegments", [])
            .FirstOrDefault()?.GetOrDefault<FPackageIndex>("AnimReference"));
    }

    (float, float) LoopOf(string montage) {
        var ps = Montage(game.LoadPackage(montage))!.GetOrDefault<FStructFallback[]>("CompositeSections", [])
            .Select(c => (Name: c.GetOrDefault<FName>("SectionName").Text, T: c.GetOrDefault<float>("LinkValue"))).OrderBy(c => c.T).ToArray();
        var i = Array.FindIndex(ps, p => p.Name.Contains("Loop"));
        return i < 0 || i + 1 >= ps.Length ? (0, 0) : (ps[i].T, ps[i + 1].T);
    }
}
