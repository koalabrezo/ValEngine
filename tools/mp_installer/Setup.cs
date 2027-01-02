using System;
using System.IO;
using System.IO.Compression;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.Linq;
using System.Reflection;
using System.Security.Cryptography;
using System.Threading;
using System.Threading.Tasks;
using System.Windows.Forms;

[assembly: AssemblyTitle("Installation de ValEngine MP-01")]
[assembly: AssemblyProduct("ValEngine MP-01")]
[assembly: AssemblyVersion("1.24.1.2")]
[assembly: AssemblyFileVersion("1.24.1.2")]

static class Package {
    public const string Backup = "Sauvegarde-avant-MP-01";
    public const string Guide = "ValEngine-MP-01.txt";
    static readonly string[] Parts = {"ValEngine.exe", "play", "licenses", "LICENSE", "THIRD_PARTY.md",
        ".env.example", "README.md", Guide, "Source-MP-01.zip"};

    static string Join(string a, string b) {
        string prefix = Path.GetFullPath(a).TrimEnd('\\') + "\\";
        string full = Path.GetFullPath(Path.Combine(prefix, b));
        if (!full.StartsWith(prefix, StringComparison.OrdinalIgnoreCase) || full == prefix || b.Contains(":"))
            throw new IOException("Chemin incorrect dans le paquet.");
        return full;
    }

    static bool Exists(string file) { return File.Exists(file) || Directory.Exists(file); }

    static void Check(string p) {
        if (Exists(p) && (File.GetAttributes(p) & FileAttributes.ReparsePoint) != 0)
            throw new IOException("Choisis un dossier sans lien symbolique ou jonction.\n" + p);
    }

    public static bool Game(string root) {
        return File.Exists(Path.Combine(root, "ValEngine.exe")) && File.Exists(Path.Combine(root, @"play\ValEngine.exe"));
    }

    public static bool Ready(string root) {
        return File.Exists(Path.Combine(root, ".env")) && File.Exists(Path.Combine(root, @"local\valorant.usmap"));
    }

    public static bool CanRestore(string root) {
        return Game(Path.Combine(root, Backup));
    }

    public static string Normalize(string p) {
        if (String.IsNullOrWhiteSpace(p)) throw new IOException("Choisis le dossier de ValEngine.");
        p = Path.GetFullPath(p.Trim().Trim('"'));
        if (p.Equals(Path.GetPathRoot(p), StringComparison.OrdinalIgnoreCase)) throw new IOException("Choisis un sous-dossier.");
        p = p.TrimEnd('\\');
        if (Game(Path.Combine(p, "ValEngine")) && !Game(p)) p = Path.Combine(p, "ValEngine");
        return p;
    }

    public static string Detect() {
        var here = AppDomain.CurrentDomain.BaseDirectory;
        string home = Environment.GetFolderPath(Environment.SpecialFolder.UserProfile);
        string fresh = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "Programs", "ValEngine-MP-01");
        var places = new List<string> {here, Path.GetFullPath(Path.Combine(here, "..")), fresh};
        foreach (var dir in new[]{Path.Combine(home, "Downloads"), Environment.GetFolderPath(Environment.SpecialFolder.DesktopDirectory),
                                   Path.Combine(home, "Games"), Environment.GetFolderPath(Environment.SpecialFolder.MyDocuments)}) {
            if (!Directory.Exists(dir)) continue;
            try { places.AddRange(Directory.GetDirectories(dir, "ValEngine*").OrderByDescending(Directory.GetLastWriteTimeUtc)); }
            catch (Exception) {}
        }
        foreach (string dir in places) {
            try { string p = Normalize(dir); if (Game(p)) return p; } catch (Exception) {}
        }
        return fresh;
    }

    static string Digest(string f) {
        using (var stream = File.OpenRead(f)) using (var sha = SHA256.Create())
            return BitConverter.ToString(sha.ComputeHash(stream)).Replace("-", "");
    }

    static void Move(string from, string to) {
        Check(from);
        if (Exists(to)) throw new IOException("Destination déjà occupée.\n" + to);
        if (Directory.Exists(from)) Directory.Move(from, to);
        else File.Move(from, to);
    }

    static void Unpack(string stage, Action<int, string> progress) {
        using (var data = Assembly.GetExecutingAssembly().GetManifestResourceStream("Payload"))
        using (var zip = new ZipArchive(data, ZipArchiveMode.Read)) {
            int n = 0;
            foreach (var entry in zip.Entries) {
                var dest = Join(stage, entry.FullName);
                if (entry.Name.Length == 0) { Directory.CreateDirectory(dest); continue; }
                Directory.CreateDirectory(Path.GetDirectoryName(dest));
                using (var input = entry.Open()) using (var output = new FileStream(dest, FileMode.CreateNew, FileAccess.Write))
                    input.CopyTo(output);
                if (new FileInfo(dest).Length != entry.Length) throw new IOException("Fichier incomplet.\n" + entry.Name);
                if (++n % 15 == 0) progress(5 + (n * 65 / Math.Max(1, zip.Entries.Count)), "Extraction de ValEngine MP-01…");
            }
        }
        if (!Game(stage) || !File.Exists(Join(stage, @"play\extractor\CUE4Parse-Natives.dll")))
            throw new IOException("Paquet incomplet.");
        foreach (string line in File.ReadAllLines(Join(stage, "manifest.sha256"))) {
            if (line.Length < 67 || Digest(Join(stage, line.Substring(66))) != line.Substring(0, 64))
                throw new IOException("Le contrôle d'intégrité a échoué. Reprends le fichier d'installation.");
        }
    }

    public static string Run(string folder, bool restore, Action<int, string> progress) {
        string root = Normalize(folder);
        using (var gate = new Mutex(false, @"Local\ValEngineMp01Install")) {
            bool held = false;
            try {
                try { held = gate.WaitOne(0); } catch (AbandonedMutexException) { held = true; }
                if (!held) throw new IOException("Une installation est déjà en cours.");
                progress(1, "Vérification de l'installation…");
                Check(root);
                bool game = Game(root);
                if (restore && !CanRestore(root)) throw new IOException("Aucune sauvegarde de la version précédente.");
                if (!game && Directory.Exists(root) && Directory.EnumerateFileSystemEntries(root).Any())
                    throw new IOException("Choisis le dossier qui contient ValEngine.exe et play, ou un dossier vide pour une première installation.");
                foreach (var proc in Process.GetProcessesByName("ValEngine")) {
                    string exe = null;
                    try { exe = proc.MainModule.FileName; } catch (Exception) {}
                    if (exe == null || exe.StartsWith(root + "\\", StringComparison.OrdinalIgnoreCase))
                        throw new IOException("Ferme ValEngine avant de continuer.");
                }
                foreach (var proc in Process.GetProcessesByName("extractor")) {
                    string exe = null;
                    try { exe = proc.MainModule.FileName; } catch (Exception) {}
                    if (exe != null && exe.StartsWith(root + "\\", StringComparison.OrdinalIgnoreCase))
                        throw new IOException("ValEngine prépare encore des fichiers. Attends la fin de la lecture.");
                }
                Directory.CreateDirectory(root);
                foreach (string name in Parts.Concat(new[]{Backup, "local"})) Check(Join(root, name));
                string backup = Join(root, Backup);
                if (Exists(backup) && !CanRestore(root)) throw new IOException("La sauvegarde est incomplète. Elle reste intacte.");
                bool first = game && !restore && !CanRestore(root) && !File.Exists(Join(root, Guide));
                string stage = Join(root, ".mp-stage-" + Guid.NewGuid().ToString("N"));
                string old = first ? backup : Join(root, "Archive-MP-" + DateTime.Now.ToString("yyyyMMdd-HHmmss") + "-" + Guid.NewGuid().ToString("N").Substring(0, 6));
                string input = restore ? backup : stage;
                var undo = new Stack<Action>();
                Action<string, string> transfer = (a, b) => {
                    Move(a, b);
                    undo.Push(delegate { Move(b, a); });
                };
                if (!restore) {
                    Directory.CreateDirectory(stage);
                    Unpack(stage, progress);
                }
                if (game) Directory.CreateDirectory(old);
                Directory.CreateDirectory(Join(root, "local"));
                try {
                    progress(78, restore ? "Restauration de la version précédente…" : "Sauvegarde et installation de MP-01…");
                    if (!restore && File.Exists(Join(root, @"play\settings.ini")))
                        File.Copy(Join(root, @"play\settings.ini"), Join(stage, @"play\settings.ini"));
                    foreach (string name in Parts) {
                        var dest = Join(root, name);
                        if (Exists(dest)) transfer(dest, Join(old, name));
                        var src = Join(input, name);
                        if (Exists(src)) transfer(src, dest);
                    }
                    if (!Game(root)) throw new IOException("Installation incomplète.");
                    if (restore) transfer(backup, Join(old, "backup-record"));
                    progress(95, "Finalisation…");
                } catch {
                    while (undo.Count > 0) undo.Pop()();
                    if (first && Directory.Exists(old) && !Directory.EnumerateFileSystemEntries(old).Any()) Directory.Delete(old);
                    throw;
                }
                if (!restore && stage.StartsWith(root + "\\.mp-stage-", StringComparison.OrdinalIgnoreCase)) {
                    Check(stage);
                    try { Directory.Delete(stage, true); } catch (IOException) {} catch (UnauthorizedAccessException) {}
                }
                return restore ? "Version précédente restaurée. L'ancienne copie MP-01 reste dans l'archive." :
                    Ready(root) ? "MP-01 est installé. Ouvre Play > Private Room pour jouer ensemble." :
                    "Jeu installé. Ajoute tes propres fichiers .env et local\\valorant.usmap avant de jouer. Voir ValEngine-MP-01.txt.";
            } finally { if (held) gate.ReleaseMutex(); }
        }
    }
}

sealed class SetupWindow : Form {
    readonly TextBox path = new TextBox();
    readonly Button pick = new Button(), install = new Button(), restore = new Button(), launch = new Button();
    readonly Label state = new Label(), note = new Label();
    readonly ProgressBar progress = new ProgressBar();
    readonly Color mint = Color.FromArgb(85, 231, 191), white = Color.FromArgb(243, 245, 249),
        blue = Color.FromArgb(35, 47, 65), muted = Color.FromArgb(182, 197, 213);
    bool busy;

    void Place(Control c, int x, int y, int w, int h, string text, float size, Color ink, bool bold) {
        c.SetBounds(x, y, w, h);
        c.ForeColor = ink;
        c.Font = new Font("Segoe UI", size, bold ? FontStyle.Bold : FontStyle.Regular);
        c.Text = text;
        Controls.Add(c);
    }

    void TextAt(int x, int y, int w, int h, string text, float size, Color ink, bool bold) {
        Place(new Label {UseMnemonic = false}, x, y, w, h, text, size, ink, bold);
    }

    void ActionButton(Button b, string text, int x, int y, int w, bool focus) {
        b.FlatStyle = FlatStyle.Flat; b.FlatAppearance.BorderSize = 0; b.Cursor = Cursors.Hand;
        b.BackColor = focus ? mint : blue;
        Place(b, x, y, w, 42, text, 10, focus ? BackColor : white, true);
    }

    void Status() {
        bool ok = false, found = false, can = false, ready = false;
        try {
            string root = Package.Normalize(path.Text);
            found = Package.Game(root); ready = Package.Ready(root);
            can = Package.CanRestore(root);
            ok = found || !Directory.Exists(root) || !Directory.EnumerateFileSystemEntries(root).Any();
        } catch (Exception) {}
        state.ForeColor = ok ? mint : Color.Salmon;
        state.Text = !ok ? "Choisis le dossier de ValEngine ou un dossier vide." : found ?
            "ValEngine détecté  /  Réglages, skins et données conservés" : "Nouvelle installation  /  Windows 64 bits";
        launch.Enabled = found && ready;
        install.Enabled = ok; restore.Enabled = can;
        note.Text = found ? "La version précédente sera sauvegardée dans le dossier du jeu. Ferme ValEngine avant l'installation." :
            "Pour jouer, il te faudra VALORANT installé sur ce PC, ton fichier .env et ton fichier local\\valorant.usmap.";
    }

    async void Apply(bool previous) {
        if (busy) return;
        if (previous && MessageBox.Show(this, "Restaurer la version sauvegardée avant MP-01 ? La version actuelle sera archivée.", "Restaurer ValEngine", MessageBoxButtons.YesNo, MessageBoxIcon.Question) != DialogResult.Yes) return;
        string folder = path.Text;
        busy = true;
        path.Enabled = pick.Enabled = launch.Enabled = restore.Enabled = install.Enabled = false;
        string result; bool success;
        try {
            result = await Task.Run(() => Package.Run(folder, previous, (n, s) => BeginInvoke((Action)delegate { progress.Value = n; note.Text = s; })));
            success = true;
        } catch (Exception ex) { result = ex.Message; success = false; }
        busy = false; pick.Enabled = path.Enabled = true;
        Status(); progress.Value = success ? 100 : 0; note.Text = result;
        if (!success) MessageBox.Show(this, result, "Installation interrompue", MessageBoxButtons.OK, MessageBoxIcon.Warning);
    }

    public SetupWindow() {
        AutoScaleDimensions = new SizeF(96, 96); AutoScaleMode = AutoScaleMode.Dpi;
        ClientSize = new Size(654, 467); FormBorderStyle = FormBorderStyle.FixedSingle;
        Text = "ValEngine  /  Installation de MP-01"; StartPosition = FormStartPosition.CenterScreen;
        MaximizeBox = false; BackColor = Color.FromArgb(16, 24, 37); Icon = Icon.ExtractAssociatedIcon(Application.ExecutablePath);
        TextAt(30, 22, 590, 22, "VALENGINE     /     MOD MULTIJOUEUR     /     1.24.01", 9, mint, true);
        TextAt(26, 45, 590, 59, "MP-01", 31, white, true);
        TextAt(30, 111, 600, 54, "Salons privés PvP 128 Hz   •   Visée, animations et agents synchronisés\r\nPouvoirs de Jett   •   Scoreboard Tab, killfeed, ping et option murs", 10, muted, false);
        TextAt(30, 181, 580, 22, "Dossier de ValEngine", 10, white, true);
        path.BackColor = blue; path.BorderStyle = BorderStyle.FixedSingle; path.AutoSize = false;
        Place(path, 30, 212, 454, 33, Package.Detect(), 10, white, false);
        ActionButton(pick, "Parcourir…", 494, 207, 130, false);
        Place(state, 30, 255, 594, 23, "", 9, mint, true);
        Place(progress, 30, 291, 594, 7, "", 9, mint, false);
        Place(note, 30, 310, 594, 68, "", 10, muted, false);
        ActionButton(install, "Installer MP-01", 30, 397, 210, true);
        ActionButton(restore, "Restaurer", 252, 397, 155, false);
        ActionButton(launch, "Lancer ValEngine", 419, 397, 205, false);
        Status();
        path.TextChanged += (s, e) => Status();
        pick.Click += delegate {
            using (var dlg = new FolderBrowserDialog {Description = "Dossier contenant ValEngine.exe et play, ou un dossier vide", SelectedPath = path.Text}) {
                if (dlg.ShowDialog(this) == DialogResult.OK) path.Text = dlg.SelectedPath;
            }
        };
        install.Click += delegate { Apply(false); };
        restore.Click += delegate { Apply(true); };
        launch.Click += delegate {
            try { string dir = Package.Normalize(path.Text); Process.Start(new ProcessStartInfo(Path.Combine(dir, "ValEngine.exe")) {WorkingDirectory = dir, UseShellExecute = false}); Close(); }
            catch (Exception ex) { MessageBox.Show(this, ex.Message); }
        };
        FormClosing += (s, e) => e.Cancel = busy;
    }

    [STAThread]
    public static int Main(string[] args) {
        try {
            if (args.Length == 2 && (args[0] == "--install" || args[0] == "--restore")) {
                Package.Run(args[1], args[0] == "--restore", (i, s) => {}); return 0;
            }
            Application.EnableVisualStyles();
            Application.SetCompatibleTextRenderingDefault(false);
            using (var form = new SetupWindow()) {
                if (args.Length == 2 && args[0] == "--preview") {
                    form.ShowInTaskbar = false; form.Opacity = 0; form.Show(); Application.DoEvents();
                    using (var bmp = new Bitmap(form.Width, form.Height)) {
                        form.DrawToBitmap(bmp, new Rectangle(Point.Empty, form.Size));
                        bmp.Save(args[1], System.Drawing.Imaging.ImageFormat.Png);
                    }
                } else Application.Run(form);
            }
            return 0;
        } catch (Exception ex) {
            if (args.Length == 0) MessageBox.Show(ex.Message, "ValEngine");
            else Console.Error.WriteLine(ex.Message);
            return 1;
        }
    }
}
