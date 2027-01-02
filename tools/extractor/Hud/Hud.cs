using System.Text;
using CUE4Parse.FileProvider;
using CUE4Parse.UE4.Assets.Exports.Engine.Font;
using CUE4Parse.UE4.Assets.Exports.Texture;

// The drawings, fonts and countdown of the game's own HUD, in one file. The places, sizes, colors and animations of each panel are in the
// application (src/app/game_hud), next to what they show; the command "widget" prints them from the game.
// "TRUl"; images: name, whether it holds linear numbers, format, width, height, mips; fonts: name, file;
// the sounds: the last three seconds before a round, a round won, a round lost and a new line in the chat, and those of the menus.
static class Hud {
    const string Panels = "/Game/UI/InGame/HUD/", Shared = Panels + "Shared/Textures/", Feed = Panels
        + "KillCallout/KillFeed_Assists/Textures/", Vfx = "/Game/VFX/Textures/",
        Charges = Shared + "AbilityCharges/TX_UI_AbilityCharge", Abilities = Panels + "Abilities/assets/NormalNew/TX_Hud_", Shipping = Panels + "Abilities/assets/ShippingIcons/", Keys = Panels + "AbiltyContainer/Prototype/assets/", Modes = "/Game/UI/Textures/GameModes/TX_UI_GameMode_",
        FreeForAll = Panels + "GameInfoHUD/FFA/Assets/TX_FFA";
    static readonly (string Name, string File)[] Drawings = [
        ("hit_side", Shared + "TX_ScreenHit_sides"), ("hit_bottom", Shared + "TX_ScreenHit_topBottom"),
        ("damage", Shared + "TX_HUD_DmgIndicator2"), ("threat", Shared + "TX_HUD_ThreatIndicator"),
        ("backing", Shared + "TX_hud_bottom_backing"), ("low", Shared + "TX_hud_bottom_lowStateBg"),
        ("outline", Shared + "TX_bottomhud_outline"), ("ornament", Shared + "TX_UI_WeaponWheelOrnament"),
        ("ammo", Panels + "assets/TX_icon_ammo"),
        ("shield", "/Game/UI/Screens/Shared/Icons/Armor/TX_UI_HUD_Shield_ChannelPack"),
        ("top_line", Shared + "TX_top_ornamate_TRGA"), ("top_score", Shared + "TX_character_container_socrebg"),
        ("top_end", Shared + "TX_character_container_endpoint_top"), ("top_clock", Shared + "TX_ammo_health_container"),
        ("top_life", Shared + "TX_Healthbar"),
        ("attackers", Panels + "GameInfoHUD/assets/TX_Symbol_Attackers_2"), ("defenders", Panels + "GameInfoHUD/assets/TX_Symbol_Defenders_2"),
        ("armor", "/Game/UI/Screens/Shared/Icons/Armor/TX_Armor_Icons_ArmorLight"),
        ("feed_point", Feed + "TX_Killfeed_Point"),
        ("feed_me", Feed + "KillfeedIcons/TX_Killfeed_MeBorder"), ("feed_head", Feed + "KillfeedIcons/TX_Kilfeed_Headshot"),
        ("feed_wall", Feed + "KillfeedIcons/TX_Kilfeed_WallPen"),
        ("feed_line", "/Game/UI/Screens/OutOfGame/Pregame/CharacterSelectV2/assets/tx_LtoR_Gradient"),
        ("fire_flames", Vfx + "Flipbook/Sarge_FireFB_C_optimized"), ("fire_smoke", Vfx + "Flipbook/Smoke-3x4"),
        ("fire_noise", Vfx + "NoiseDissolve/tex_tile_01_Grayscale"), ("fire_shape", Vfx + "Mask/tex_flameGradient_01"),
        ("caps", Shared + "TX_AnnouncementEndCaps"), ("glitch", Shared + "TX_GlitchTexture"), ("banner", Shared + "TX_Grad_Backing"),
        ("key", Keys + "TX_Icon_Keyboard_Prompt_Fill"), ("mouse", Keys + "TX_Icon_Mouse_Prompt_FullWhite"),
        ("mouse_left", Keys + "TX_Icon_Mouse_Prompt_M1"), ("mouse_right", Keys + "TX_Icon_Mouse_Prompt_M2"),
        ("mouse_wheel", Keys + "TX_Icon_Mouse_Prompt_M3"),
        ("charge:1_1", Charges + "1_1"), ("charge:2_1", Charges + "2_1"), ("charge:2_2", Charges + "2_2"),
        ("charge_base", Shared + "AbilityCharges/TX_UI_ChargeBaseOrnament"), ("ability_split", Shared + "TX_bottomhud_seperator"),
        ("ultimate", "/Game/UI/InGame/HUD/GameInfoHUD/assets/TX_Icon_gradiantNav"),
        ("ability_kill", "/Game/UI/Screens/Shared/Icons/MatchOutcomes/TX_Icon_HUD_KillCircle"),
        // of each agent that has them here, in the order of their keys
        ("ability:Wushu:0", Shipping + "Wushu/TX_Wushu_Smoke"), ("ability:Wushu:1", Shipping + "Wushu/TX_Wushu_Boost"),
        ("ability:Wushu:2", Shipping + "Wushu/TX_Wushu_Dash"), ("ability:Wushu:3", Shipping + "Wushu/TX_Wushu_Daggers"),
        ("prompt_crown", Panels + "Abilities/assets/TargetingTextures/TX_Button_Prompt_Crown"), ("prompt_sides", Panels + "Abilities/assets/TargetingTextures/TX_Button_Prompt_Base"),
        ("prompt_base", Panels + "Abilities/assets/TargetingTextures/TX_2ButtonPrompt_Base"),
        ("ability_back", "/Game/UI/Screens/Shared/Magic/Ether_Smoke_Anim"), ("ability_front", "/Game/UI/Screens/Shared/Magic/Ether_Spark_Anim"),
        // what each of the two buttons of the mouse does with one of them in the hands
        ("prompt:Wushu:3:0", Abilities + "Wushu_X_Dagger"), ("prompt:Wushu:3:1", Abilities + "Icons_Abilities_WushuULT"),
        ("kill:Jett:X", Abilities + "Wushu_X_Dagger"),
        ("chat_arrow", "/Game/UI/OutOfGame/MainMenu/Social/assets/TX_icon_chatNotPinned"),
        ("spike", "/Game/UI/Screens/Shared/Icons/Weapons/TX_Icon_Bomb_v2"),
        ("spike_planted", "/Game/UI/Screens/Shared/Icons/Weapons/TX_Icon_Bomb_v2_flipped"),
        ("site:A", "/Game/UI/InGame/HUD/Minimap/assets/TX_HUD_Minimap_SiteA"),
        ("site:B", "/Game/UI/InGame/HUD/Minimap/assets/TX_HUD_Minimap_SiteB"),
        ("site:C", "/Game/UI/InGame/HUD/Minimap/assets/TX_HUD_Minimap_SiteC"),
        // the top of a deathmatch, and its announcements
        ("ffa_card", FreeForAll + "PC_BG"), ("ffa_back", FreeForAll + "_AnnouncmentBGAlpha"),
        ("ffa_color", FreeForAll + "_Announcment_PlayerColor"), ("ffa_border", FreeForAll + "_AnnouncmentBorder"),
        ("ffa_band", Panels + "KillCallout/assets/TX_HUD_CombatReport_BarGradiant"),
        ("mode:Deathmatch", Modes + "Cover_Deathmatch"),
        ("shop_frame", "/Game/UI/InGame/Shop/Assets/Textures/TX_UI_InGameShop_ScreenFrameOrnaments"),
        ("shop_side", "/Game/UI/InGame/Shop/Assets/Textures/TX_UI_Shop_ItemDetailOrnament"),
        ("shop_doll", "/Game/GameModes/_Core/StageLoadouts/Textures/TX_UI_WeaponDetailDoll"),
        ("shop_doll_ring", "/Game/GameModes/_Core/StageLoadouts/Textures/TX_UI_WeaponDetailDollOrnament"),
        // of each place of the main menu, by the name of its map; loading: while it opens
        ("loading:Menu", "/Game/UI/OutOfGame/MainMenu/Backgrounds/UI_HomepageFallback"),
        ("loading:Skins", "/Game/UI/OutOfGame/Transitions/Assets/Loading_Range"),
        ("mode:Rhythm", Modes + "AROS"),
        ("mode:Skins", Modes + "Range")];
    // every map of the game: how its files call it, its name and the picture seen while it opens
    static readonly (string File, string Name, string? Loading)[] Maps = [("Ascent", "Ascent", "Loading_Ascent"), ("Bonsai", "Split", "Loading_Split"),
        ("Triad", "Haven", "Loading_Haven"), ("Duality", "Bind", "Loading_Bind"), ("Port", "Icebox", "Loading_Icebox"), ("Foxtrot", "Breeze", "Valorant_Loading_Breeze"),
        ("Canyon", "Fracture", "Loading_Canyon"), ("Pitt", "Pearl", "Loading_Pearl"), ("Jam", "Lotus", "Loading_Lotus"), ("Juliett", "Sunset", null),
        ("Infinity", "Abyss", "Valorant_Loading_Abyss"), ("Rook", "Corrode", "Valorant_Loading_Corrode"), ("Plummet", "Summit", "Valorant_Loading_Summit")];
    static readonly (string Name, string File)[] Fonts = [("Regular", "DINNext_Regular"), ("Medium", "DINNext_Medium"), ("Bold", "DINNext_Bold"),
        ("Light", "DINNext_Light"), ("Title", "Tungsten-Bold")];

    public static int Read(DefaultFileProvider game, string output) {
        var images = Drawings.ToList();
        foreach (var (file, name, loading) in Maps) {
            images.Add(("mode:" + file, $"/Game/UI/Textures/MapBackgrounds/TX_UI_Background_Map_{name}_Lobby"));
            if (loading != null) images.Add(("loading:" + file, "/Game/UI/OutOfGame/Transitions/Assets/" + loading));
            var mapUiPath = $"/Game/Maps/{file}/{file}_UIData";
            if (game.Files.ContainsKey($"ShooterGame/Content/Maps/{file}/{file}_UIData.uasset")) {
                var ui = Stats.Inheritance(Stats.Standard(game, mapUiPath));
                if (Stats.Package(Stats.Value(ui, "DisplayIcon")) is {} minimapTex) {
                    var revealed = game.Files.Keys.FirstOrDefault(k => k.Contains($"/Maps/{file}/", StringComparison.OrdinalIgnoreCase)
                        && k.EndsWith("_Minimap_Revealed.uasset", StringComparison.OrdinalIgnoreCase));
                    if (revealed != null) minimapTex = "/Game" + revealed["ShooterGame/Content".Length..^".uasset".Length];
                    images.Add(("minimap:" + file, minimapTex));
                }
            }
        }
        foreach (var (name, _, _) in Weapon.All) {
            // what the inventory and the killfeed show is on the data of the weapon's interface
            var ui = new Weapon(game, name).Interface();
            if (Stats.Package(Stats.Value(ui, "DisplayIcon")) is {} icon) images.Add(("gun:" + name, icon));
            if (Stats.Package(Stats.Value(ui, "KillStreamIcon")) is {} kill) images.Add(("kill:" + name, kill));
        }
        images.Add(("gun:Knife", "/Game/UI/Screens/Shared/Icons/Weapons/icons/TX_Hud_Knife_Standard"));
        images.Add(("kill:Knife", Panels + "KillCallout/assets/TX_Hud_Knife_Standard_S"));
        // the icon of DmgType_FallDamage
        images.Add(("kill:Fall", Stats.Package(Stats.Value(Stats.Inheritance(Stats.Standard(game, "/Game/DamageTypesShared/DmgType_FallDamage")), "KillIcon.Texture"))!));
        foreach (var (file, feed, icon) in Weapon.Faces(game)) {
            images.Add(("agent:" + file, feed));
            images.Add(("face:" + file, icon));
        }

        using var body = new MemoryStream();
        var good = 0;
        using (var w = new BinaryWriter(body, Encoding.UTF8, true))
            foreach (var (name, file) in images)
                try {
                    var t = new Materials(game) { OfWeapon = true };
                    if (t.Tex(game.LoadPackageObject<UTexture2D>(file)) < 0) throw new InvalidDataException("format not read");
                    var x = t.Textures[0];
                    Weapon.Text(w, name);
                    w.Write(x.Srgb ? 0 : 1);
                    w.Write((int)x.Format);
                    w.Write(x.W);
                    w.Write(x.H);
                    w.Write(x.Mips.Length);
                    foreach (var m in x.Mips) {
                        w.Write(m.Length);
                        w.Write(m);
                    }
                    good++;
                    if (Environment.GetEnvironmentVariable("EXTRACTOR_LOGIC") != null)
                        Console.WriteLine($"{name}\t{x.Format}\t{x.W}x{x.H}\t{(x.Srgb ? "srgb" : "linear")}");
                } catch (Exception e) {
                    Log.Step("Notice", $"{name} not read: {e.Message} ({file})");
                }
        using (var s = new BinaryWriter(File.Create(output + ".partial"))) {
            s.Write("TRUl"u8);
            s.Write(good);
            body.WriteTo(s.BaseStream);
            s.Write(Fonts.Length);
            foreach (var (name, f) in Fonts) {
                var data = game.LoadPackageObject<UFontFace>("/Game/UI/Fonts/FinalFonts/" + f).FontFaceData?.Data
                    ?? game.SaveAsset("ShooterGame/Content/UI/Fonts/FinalFonts/" + f + ".ufont");
                Weapon.Text(s, name);
                s.Write(data.Length);
                s.Write(data);
            }
            Weapon.SaveSounds(game, s, ["Play_Ares_Mode_Bomb_BarrierCountdown", "Play_sfx_UI_RoundWon", "Play_sfx_UI_RoundLost", "Play_UI_MainLobby_ChatTick",
                "Play_UI_MainLobby_ButtonHover", "Play_UI_MainLobby_NavBarClick", "Play_UI_Collection_SubNav_Hover",
                "Play_UI_Collection_GunHover", "Play_UI_Collection_GunSelect", "Play_UI_Collection_SkinEquip",
                "Play_UI_CharacterSelect_ChooseHover", "Play_UI_CharacterSelect_Choose",
                "Play_UI_Shop_Open", "Play_UI_Shop_Close", "Play_UI_Shop_Mouseover", "Play_UI_Shop_Item_Buy", "Play_UI_MainLobby_MenuDropDown",
                "Play_UI_MainLobby_ExitPanel_Open", "Play_UI_MainLobby_ExitPanel_Close",
                "UI_ModelViewer_Skins_Pressed", "Play_UI_MatchFound_Sweetener"], layeredFrom: 4);
        }
        File.Move(output + ".partial", output, true);
        var outDir = Path.GetDirectoryName(output) ?? ".";
        WriteCallouts(game, Path.Combine(outDir, "callouts.txt"));
        Log.Step("HUD of the game ready", $"{good} drawings of {images.Count}, {Fonts.Length} fonts");
        return good == images.Count ? 0 : 1;
    }

    static string SuperPrefix(string? sr) {
        if (string.IsNullOrEmpty(sr)) return "";
        var s = sr.Contains("::") ? sr[(sr.LastIndexOf("::") + 2)..] : sr;
        return s switch {
            "A" => "A",
            "B" => "B",
            "C" => "C",
            "Mid" => "Mid",
            "AttackerSide" => "Attacker Side",
            "DefenderSide" => "Defender Side",
            _ => ""
        };
    }

    static void WriteCallouts(DefaultFileProvider game, string path) {
        var lines = new List<string>();
        foreach (var (file, _, _) in Maps) {
            var folder = $"/Maps/{file}/";
            var pkg = game.Files.Keys.FirstOrDefault(k => k.Contains(folder, StringComparison.OrdinalIgnoreCase)
                && (k.EndsWith("_CalloutVolumes.umap", StringComparison.OrdinalIgnoreCase)
                    || k.EndsWith("_Callout_Volumes.umap", StringComparison.OrdinalIgnoreCase)));
            if (pkg == null) continue;
            try {
                var exports = game.LoadPackage("/Game" + pkg["ShooterGame/Content".Length..^".umap".Length]).GetExports().ToArray();
                foreach (var region in exports.Where(e => e.ExportType.Contains("CalloutRegion", StringComparison.OrdinalIgnoreCase) && !e.Name.StartsWith("Default__"))) {
                    var rname = region.GetOrDefault<CUE4Parse.UE4.Objects.Core.i18N.FText?>("RegionName")?.Text?.Trim() ?? "";
                    if (string.IsNullOrWhiteSpace(rname)) continue;
                    var super = SuperPrefix(region.GetOrDefault<CUE4Parse.UE4.Objects.UObject.FName>("SuperRegion").Text);
                    var full = (super.Length > 0 && !rname.StartsWith(super, StringComparison.OrdinalIgnoreCase)) ? $"{super} {rname}" : rname;
                    var prio = region.GetOrDefault("Priority", 0);
                    var root = exports.FirstOrDefault(e => e.Outer?.Name == region.Name && e.Name.Contains("Root", StringComparison.OrdinalIgnoreCase));
                    var rootLoc = root?.GetOrDefault("RelativeLocation", CUE4Parse.UE4.Objects.Core.Math.FVector.ZeroVector) ?? CUE4Parse.UE4.Objects.Core.Math.FVector.ZeroVector;
                    var rootRot = (root?.GetOrDefault("RelativeRotation", new CUE4Parse.UE4.Objects.Core.Math.FRotator(0, 0, 0)) ?? new CUE4Parse.UE4.Objects.Core.Math.FRotator(0, 0, 0)).Quaternion();
                    var rootScale = root?.GetOrDefault("RelativeScale3D", CUE4Parse.UE4.Objects.Core.Math.FVector.OneVector) ?? CUE4Parse.UE4.Objects.Core.Math.FVector.OneVector;
                    foreach (var sub in exports.Where(e => e.Outer?.Name == region.Name && (e.ExportType.Contains("Subregion", StringComparison.OrdinalIgnoreCase) || e.ExportType == "BoxComponent" || e.ExportType == "StaticMeshComponent"))) {
                        var loc = sub.GetOrDefault("RelativeLocation", CUE4Parse.UE4.Objects.Core.Math.FVector.ZeroVector);
                        var rot = rootRot * sub.GetOrDefault("RelativeRotation", new CUE4Parse.UE4.Objects.Core.Math.FRotator(0, 0, 0)).Quaternion();
                        var sc = sub.GetOrDefault("RelativeScale3D", CUE4Parse.UE4.Objects.Core.Math.FVector.OneVector);
                        var wLoc = rootLoc + rootRot.RotateVector(new(loc.X * rootScale.X, loc.Y * rootScale.Y, loc.Z * rootScale.Z));
                        var boxExt = sub.GetOrDefault("BoxExtent", new CUE4Parse.UE4.Objects.Core.Math.FVector(50, 50, 50));
                        var ext = new CUE4Parse.UE4.Objects.Core.Math.FVector(boxExt.X * rootScale.X * sc.X, boxExt.Y * rootScale.Y * sc.Y, boxExt.Z * rootScale.Z * sc.Z);
                        var orig = CUE4Parse.UE4.Objects.Core.Math.FVector.ZeroVector;
                        if (sub.GetOrDefault<CUE4Parse.UE4.Objects.UObject.FPackageIndex>("StaticMesh")?.Load<CUE4Parse.UE4.Assets.Exports.StaticMesh.UStaticMesh>() is {} sm
                            && sm.RenderData?.Bounds is {} b) {
                            orig = new(b.Origin.X * rootScale.X * sc.X, b.Origin.Y * rootScale.Y * sc.Y, b.Origin.Z * rootScale.Z * sc.Z);
                            ext = new(b.BoxExtent.X * rootScale.X * sc.X, b.BoxExtent.Y * rootScale.Y * sc.Y, b.BoxExtent.Z * rootScale.Z * sc.Z);
                        }
                        var min = new CUE4Parse.UE4.Objects.Core.Math.FVector(float.PositiveInfinity, float.PositiveInfinity, float.PositiveInfinity);
                        var max = new CUE4Parse.UE4.Objects.Core.Math.FVector(float.NegativeInfinity, float.NegativeInfinity, float.NegativeInfinity);
                        for (var ix = -1; ix <= 1; ix += 2)
                            for (var iy = -1; iy <= 1; iy += 2)
                                for (var iz = -1; iz <= 1; iz += 2) {
                                    var p = wLoc + rot.RotateVector(new(orig.X + ix * ext.X, orig.Y + iy * ext.Y, orig.Z + iz * ext.Z));
                                    min = new(Math.Min(min.X, p.X), Math.Min(min.Y, p.Y), Math.Min(min.Z, p.Z));
                                    max = new(Math.Max(max.X, p.X), Math.Max(max.Y, p.Y), Math.Max(max.Z, p.Z));
                                }
                        lines.Add($"{file}\t{full}\t{prio}\t{min.X:0.##}\t{min.Y:0.##}\t{min.Z:0.##}\t{max.X:0.##}\t{max.Y:0.##}\t{max.Z:0.##}");
                    }
                }
            } catch {}
        }
        File.WriteAllLines(path + ".partial", lines, new UTF8Encoding(false));
        File.Move(path + ".partial", path, true);
        Log.Step("Callout regions ready", $"{lines.Count} volumes");
    }
}
