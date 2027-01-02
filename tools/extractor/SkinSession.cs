using System.Text;
using CUE4Parse.FileProvider;

// An anonymous pipe from the Collection, one request at a time. Only the two
// catalog fields cross the pipe. Files always go under the chosen data folder.
// EOF means the app closed. The regular single-skin command stays available.
static class SkinSession {
    public static int Run(DefaultFileProvider game, string data) {
        using var input = new StreamReader(Console.OpenStandardInput(), new UTF8Encoding(false, true));
        using var reply = Console.OpenStandardOutput();
        void Signal(char c) {
            reply.WriteByte((byte)c);
            reply.Flush();
        }
        game.ReadShaderMaps = true;
        // If the player equips immediately, start the conversion while the
        // indexes are still building. Only wait for a table at its first use.
        var warm = Task.WhenAll(Task.Run(() => AudioBanks.For(game)), Task.Run(() => Paints.Prepare(game)),
            Task.Run(() => AssetNames.Equipment(game)));
        var first = Task.Run(input.ReadLine);
        if (Task.WhenAny(first, warm).GetAwaiter().GetResult() == warm) {
            warm.GetAwaiter().GetResult();
            Signal('R');
        }
        var folder = Path.Combine(data, "skins");
        for (var request = first.GetAwaiter().GetResult(); request != null; request = input.ReadLine()) {
            var fields = request.Split('\t');
            var ok = false;
            using (var log = new StreamWriter(new FileStream(Path.Combine(data, "read.log"),
                FileMode.Create, FileAccess.Write, FileShare.ReadWrite), new UTF8Encoding(false)) { AutoFlush = true }) {
                Console.SetOut(log);
                Log.Restart();
                Signal('B');
                try {
                    if (fields.Length != 2 || fields.Any(x => !x.StartsWith("/Game/", StringComparison.Ordinal)
                        || x.Contains('\\') || x.Contains("..") || x.Any(char.IsControl)))
                        throw new InvalidDataException("Invalid skin selection.");
                    var name = Path.GetFileName(fields[0]);
                    if (name.Length == 0 || name.IndexOfAny(Path.GetInvalidFileNameChars()) >= 0)
                        throw new InvalidDataException("Invalid skin file name.");
                    var file = Path.Combine(folder, name + ".weapon");
                    Weapon.ConvertSkin(game, file, fields[0], fields[1]);
                    Versions.Done(file);
                    ok = true;
                } catch (Exception e) {
                    log.WriteLine($"Unhandled exception. {e.GetType().Name}: {e.Message}");
                    log.WriteLine(e.StackTrace);
                } finally {
                    Console.SetOut(Console.Error);
                }
            }
            Signal(ok ? '1' : '2');
            if (!ok) return 1;  // a failed conversion may have left partially loaded packages
        }
        return 0;
    }
}
