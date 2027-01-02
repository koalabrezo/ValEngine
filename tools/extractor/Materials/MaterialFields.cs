using CUE4Parse.UE4.Assets.Exports;
using CUE4Parse.UE4.Assets.Exports.Material;
using CUE4Parse.UE4.Objects.UObject;

// Some installed builds load the property list but leave the convenience fields empty.
// Preserve decoded values when present and look up only missing ones in the same instance.
static class MaterialFields {
    // A newer schema lists the translucency-depth upgrade fields even on
    // older cooked materials. An invalid bool aborts the entire shader read.
    // Probe a known first-person shader before and after the adjustment.
    // Changes apply only to this reader's in-memory schema.
    public static void CheckWeaponLayout(CUE4Parse.FileProvider.DefaultFileProvider game) {
        var types = game.MappingsContainer?.MappingsForGame.Types;
        if (types == null || !types.TryGetValue("Material", out var mat) ||
            !types.TryGetValue("MaterialInstanceBasePropertyOverrides", out var ov) ||
            mat.PropertyCount != 140 || ov.PropertyCount != 61 ||
            mat.Properties.GetValueOrDefault(91)?.Name != "bTranslucencyDepthModeUpgradeRequired" ||
            ov.Properties.GetValueOrDefault(26)?.Name != "bOverride_TranslucencyDepthMode" ||
            ov.Properties.GetValueOrDefault(39)?.Name != "TranslucencyDepthMode") return;
        game.ReadShaderMaps = true;
        bool Works() {
            const string sample = "/Game/Equippables/Melee/Mythic/Materials/Melee_Mythic_Combustion_MI";
            const string root = "/Game/Equippables/_Core/Materials/1P_Weapon_Mat_Base_V5";
            return game.TryLoadPackageObject<UMaterialInstanceConstant>(sample, out var mi) &&
                mi.Parent != null && Paints.ForLow(mi) != null &&
                game.TryLoadPackageObject<UMaterial>(root, out var m) && Paints.ForLow(m) != null;
        }
        if (Works()) return;
        static Action Adjust(CUE4Parse.MappingsProvider.Struct schema, params int[] omit) {
            var original = schema.Properties;
            int count = schema.PropertyCount;
            schema.Properties = original.Where(k => !omit.Contains(k.Key)).ToDictionary(
                k => k.Key - omit.Count(i => i < k.Key), k => (CUE4Parse.MappingsProvider.PropertyInfo)k.Value.Clone());
            foreach (var (index, field) in schema.Properties) field.Index = index;
            schema.PropertyCount -= omit.Length;
            return () => { schema.Properties = original; schema.PropertyCount = count; };
        }
        var undoMat = Adjust(mat, 91);
        var undoOverrides = Adjust(ov, 26, 39);
        if (!Works()) { undoMat(); undoOverrides(); }
        else Log.Step("Weapon materials", "using compatible first-person shader layout");
    }

    public static FPackageIndex? Source(this UMaterialInstance? m) =>
        m?.Parent ?? m?.GetOrDefault<FPackageIndex?>("Parent");
    public static FTextureParameterValue[] TexturesOf(this UMaterialInstanceConstant m) =>
        m.TextureParameterValues is { Length: > 0 } v ? v : m.GetOrDefault<FTextureParameterValue[]>("TextureParameterValues", []);
    public static FVectorParameterValue[] ColorsOf(this UMaterialInstanceConstant m) =>
        m.VectorParameterValues is { Length: > 0 } v ? v : m.GetOrDefault<FVectorParameterValue[]>("VectorParameterValues", []);
    public static FScalarParameterValue[] NumbersOf(this UMaterialInstanceConstant m) =>
        m.ScalarParameterValues is { Length: > 0 } v ? v : m.GetOrDefault<FScalarParameterValue[]>("ScalarParameterValues", []);
    public static FStaticParameterSet? SwitchesOf(this UMaterialInstanceConstant m) =>
        m.StaticParameters ?? m.GetOrDefault<FStaticParameterSet?>("StaticParameters");
    public static FMaterialInstanceBasePropertyOverrides? OverridesOf(this UMaterialInstanceConstant m) =>
        m.BasePropertyOverrides ?? m.GetOrDefault<FMaterialInstanceBasePropertyOverrides?>("BasePropertyOverrides");
}
