// OneeChanZ setup: builds the port on the player's own PC, from their own disc. The port can't be
// shared as an exe (the recompiled code is a translation of the game), so this sets up what the
// build needs and runs it: a portable toolchain (get-toolchain.ps1, built in) and the Visual C++
// runtime, the OneeChanZ source, the patched ReXGlue SDK (build-sdk.ps1), the game
// files from the disc image (rexglue vfs dump), the game build (build.ps1) and the options in
// onechanz.toml. Built by build.bat with the .NET Framework 4 C# compiler that ships with Windows.
// This file is the setup itself and its command line; SetupWindow.cs is the window and
// SetupControls.cs its Controls tab.
using System;
using System.Collections.Generic;
using System.ComponentModel;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Net;
using System.Security.Cryptography;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading;

[assembly: System.Reflection.AssemblyTitle("OneeChanZ Setup")]
[assembly: System.Reflection.AssemblyDescription("Builds the OneeChanZ PC port from your own game disc")]
[assembly: System.Reflection.AssemblyProduct("OneeChanZ")]
[assembly: System.Reflection.AssemblyCompany("OneeChanZ project")]
[assembly: System.Reflection.AssemblyCopyright("MIT License, github.com/d4rksp4rt4n/OneeChanZ")]
[assembly: System.Reflection.AssemblyVersion(Setup.Version + ".0")]
[assembly: System.Reflection.AssemblyFileVersion(Setup.Version + ".0")]
[assembly: System.Reflection.AssemblyInformationalVersion(Setup.Version)]
[assembly: System.Runtime.Versioning.TargetFramework(".NETFramework,Version=v4.8")]  // per-monitor DPI needs it

// The settings in onechanz.toml the setup shows (the same ones as the game's own launcher).
class Options
{
    public int Scale = 2;            // 1 to 3: 720p, 1440p, 4K
    public int Filter = 5;           // anisotropic_override: -1 (game default) to 5 (16x)
    public int Upscale;              // 0 bilinear, 1 FSR 1, 2 CAS
    public int FsrSharp = 90, CasSharp;  // percent, each upscaler keeps its own
    public int Aa;                   // 0 off, 1 FXAA, 2 FXAA extreme
    public int Blur = 22;            // texture_lod_bias in tenths
    public int Fov = 100;            // percent of the game's own
    public int Monitor;              // 0 or 1 the main one, then the others in Windows' order
    public bool MuteBack;            // no sound while another window is in front
    public bool English = true, Mips = true, Vsync = true, Fullscreen = true, Spacing = true, Keyboard, Coop, Launcher = true, SkipIntro;
    public Controls Controls = new Controls();
}

enum DlcState { New, Installed }
class Package { public string File, Name, Display; public DlcState State; }

class Setup
{
    public const string Version = "1.2";
    const string RepoUrl = "https://github.com/d4rksp4rt4n/OneeChanZ.git";
    // SHA-1 of default.xexp in the title update (0.0.2.3) the port is built for.
    const string UpdateSha1 = "27681C6906E19ED2A3E3038F14669D3D59E64DC4";
    // SHA-1 of the supported default.xex after its header (the header differs between dumps).
    const string XexImageSha1 = "82FD2AA3EDAB7E49D515031A1D5C4E8357C9D8EB";
    public const string MsLicense = "https://go.microsoft.com/fwlink/?LinkId=2086102";
    const long NeededBytes = 20L << 30;  // disc files, SDK and game builds

    // Where the setup's exe is; setup.log goes there.
    static readonly string Here = Path.GetDirectoryName(System.Reflection.Assembly.GetExecutingAssembly().Location);

    // Where things go: <root>\OneeChanZ (source), <root>\tools (SDK), <root>\Game\GAME (game).
    // Run from the source's setup folder, the root is the folder above the source.
    public string Root { get; private set; }
    public string Repo { get; private set; }
    public readonly bool InRepo;
    string Toolchain { get { return Path.Combine(Root, @"tools\toolchain"); } }
    public string Sdk { get { return Path.Combine(Root, @"tools\rexglue-src\out\install\win-amd64\bin\rexglue.exe"); } }
    string GameDir { get { return Path.Combine(Root, @"Game\GAME"); } }  // where onechanz_manifest.toml looks for it
    string Xex { get { return Path.Combine(GameDir, "default.xex"); } }
    string UpdateFile { get { return Path.Combine(GameDir, "default.xexp"); } }
    string Media { get { return Path.Combine(GameDir, "Sys"); } }  // marker folder of the game data
    public string GameExe { get { return Path.Combine(Repo, @"out\build\win-amd64\RelWithDebInfo\onechanz.exe"); } }
    string ConfigFile { get { return Path.Combine(Path.GetDirectoryName(GameExe), "onechanz.toml"); } }
    public readonly Options Options = new Options();

    // RecompLauncher (and anyone without the window): --prepare sets up and builds, printing
    // "progress <0..1> <text>" lines; --play starts the built game and returns its exit code.
    static TextWriter cli;
    public static readonly bool Launcher = Environment.GetEnvironmentVariable("RECOMPLAUNCHER") == "1";
    static bool acceptMs;

    // Set by the window; unused from the command line.
    public Action<string> Logged;                // a line for its log (any thread)
    public Action<int> Step = i => { };          // which of the five build steps started (any thread)
    public Func<bool> AskLicense;                // ask the player to accept Microsoft's license
    public Action<Action> OnUi = a => a();       // run on the window's thread
    public Action Collect;                       // put the window's choices into Options before saving
    public Action DlcChanged = () => { };
    public bool LicenseDeclined;

    [STAThread]
    static int Main(string[] args)
    {
        bool prepare = args.Contains("--prepare"), playCli = args.Contains("--play");
        if (!prepare && !playCli) return ShowWindow();
        cli = TextWriter.Synchronized(new StreamWriter(Console.OpenStandardOutput(), new UTF8Encoding(false)) { AutoFlush = true });
        try { return prepare ? new Setup().Prepare(args) : new Setup().PlayAndWait(args.Where(a => a != "--play")); }
        catch (Exception e) { cli.WriteLine("Error: " + e.Message); return 1; }
    }
    static int ShowWindow() { SetupWindow.Run(new Setup()); return 0; }  // apart, so the command line loads no UI
    static string Arg(string[] args, string name)
    {
        var a = args.FirstOrDefault(x => x.StartsWith(name + "="));
        return a == null ? null : a.Substring(name.Length + 1).Trim('"');
    }
    static void Progress(double at, string text)
    {
        if (cli != null) cli.WriteLine("progress " + at.ToString("0.00", System.Globalization.CultureInfo.InvariantCulture) + " " + text);
    }

    Setup()
    {
        string up = Path.GetDirectoryName(Here);
        InRepo = up != null && File.Exists(Path.Combine(up, "onechanz_manifest.toml"));
        Repo = InRepo ? up : Path.Combine(Here, "OneeChanZ");
        Root = InRepo ? Path.GetDirectoryName(up) : Here;
        LoadOptions();
    }

    // Another folder for the source, the tools and the game; false if it stays as it is.
    public bool SetRoot(string path)
    {
        if (InRepo || string.IsNullOrWhiteSpace(path)) return false;
        string full;
        try { full = Path.GetFullPath(path.Trim()); } catch { return false; }
        if (string.Equals(full, Root, StringComparison.OrdinalIgnoreCase)) return false;
        Root = full;
        Repo = Path.Combine(Root, "OneeChanZ");
        LoadOptions();
        return true;
    }

    // Written last by a prepare that worked, with the setup version: a new release builds again.
    string Marker { get { return Path.Combine(Root, ".oneechanz-built"); } }
    int Prepare(string[] args)
    {
        acceptMs = args.Contains("--accept-microsoft-license");
        foreach (string left in new[] { "_disc", "_update" })  // a stopped run's
            try { if (Directory.Exists(Path.Combine(Root, left))) Directory.Delete(Path.Combine(Root, left), true); } catch { }
        // DLC packages, one per argument: --dlc1=<file> and so on. Checked before the long steps.
        // The game's other packages in the same folder are added too, so one pick is enough.
        var dlc = new List<Package>();
        foreach (var a in args.Where(x => x.StartsWith("--dlc") && x.Contains("=")))
        {
            string id = a.Substring(2, a.IndexOf('=') - 2), pick = Arg(args, "--" + id);
            if (PackageName(pick) == null) { WrongInput(id, "That isn't a DLC package of this game."); return 1; }
            foreach (var f in new[] { pick }.Concat(Directory.GetFiles(Path.GetDirectoryName(Path.GetFullPath(pick)))))
            {
                string name = PackageName(f);
                if (name != null && !dlc.Any(k => Path.GetFileName(k.File) == Path.GetFileName(f)))
                    dlc.Add(new Package { File = f, Name = name.Length > 0 ? name : Path.GetFileName(f), Display = name });
            }
        }
        bool built = File.Exists(Marker) && File.ReadAllText(Marker).Trim() == Version && File.Exists(GameExe) && GameReady();
        if (!built)
        {
            File.Delete(Marker);
            if (!Build(Arg(args, "--game"), Arg(args, "--update"))) return 1;
        }
        Packages.Clear(); Packages.AddRange(dlc);
        MarkDlc();
        bool newDlc = Packages.Any(k => k.State == DlcState.New);
        if (newDlc) { Progress(0.97, "Installing DLC"); if (!InstallDlc()) return 1; }
        File.WriteAllText(Marker, Version);
        Progress(1, built && !newDlc ? "Already built" : "Ready");
        return 0;
    }
    int PlayAndWait(IEnumerable<string> extra)
    {
        if (!File.Exists(GameExe)) { cli.WriteLine("The game isn't built yet: run the setup first."); return 1; }
        string error = SaveOptions();  // also points title.game_root here if the folder moved
        if (error != null) cli.WriteLine(error);
        var psi = new ProcessStartInfo(GameExe, string.Join(" ", new[] { "--play" }.Concat(extra.Select(a => "\"" + a + "\""))))
        { UseShellExecute = false, WorkingDirectory = Path.GetDirectoryName(GameExe) };
        using (var p = Process.Start(psi)) { p.WaitForExit(); return p.ExitCode; }
    }
    // Says why a file the player chose can't be used; RecompLauncher goes back to that file's row.
    bool WrongInput(string id, string reason)
    {
        Log(reason);
        if (cli != null) cli.WriteLine("wrong-input " + id + " " + reason);
        return false;
    }

    // ---- update check: a newer setup release, or new source commits (Set up and build gets them) ----
    // found(text, url) is called on a background thread; url is null for new source commits.
    public void CheckUpdates(Action<string, string> found)
    {
        var t = new Thread(() =>
        {
            try
            {
                ServicePointManager.SecurityProtocol |= SecurityProtocolType.Tls12;
                string release = GitHub("releases/latest");
                var tag = Regex.Match(release, "\"tag_name\"\\s*:\\s*\"setup-v([0-9.]+)\"");
                var page = Regex.Match(release, "\"html_url\"\\s*:\\s*\"(https://github.com/[^\"]+/releases/tag/[^\"]+)\"");
                if (tag.Success && page.Success && new System.Version(tag.Groups[1].Value) > new System.Version(Version))
                {
                    found("Setup " + tag.Groups[1].Value + " is out: download it", page.Groups[1].Value);
                    return;
                }
                string local = InRepo ? null : LocalHead();
                if (local == null) return;
                var remote = Regex.Match(GitHub("commits/HEAD"), "\"sha\"\\s*:\\s*\"([0-9a-f]{40})\"");
                if (remote.Success && remote.Groups[1].Value != local) found("Game update available: press Set up and build", null);
            }
            catch { }  // offline or rate limited: no notice
        });
        t.IsBackground = true;
        t.Start();
    }
    static string GitHub(string path)
    {
        using (var w = new WebClient())
        {
            w.Headers[HttpRequestHeader.UserAgent] = "OneeChanZ-setup";
            w.Headers[HttpRequestHeader.Accept] = "application/vnd.github+json";
            return w.DownloadString("https://api.github.com/repos/d4rksp4rt4n/OneeChanZ/" + path);
        }
    }
    // The source's checked-out commit, read from .git (no Git needed).
    string LocalHead()
    {
        try
        {
            string git = Path.Combine(Repo, ".git"), head = File.ReadAllText(Path.Combine(git, "HEAD")).Trim();
            if (!head.StartsWith("ref: ")) return head;
            string name = head.Substring(5), loose = Path.Combine(git, name.Replace('/', '\\'));
            if (File.Exists(loose)) return File.ReadAllText(loose).Trim();
            var packed = File.ReadAllLines(Path.Combine(git, "packed-refs")).FirstOrDefault(l => l.EndsWith(" " + name));
            return packed == null ? null : packed.Split(' ')[0];
        }
        catch { return null; }
    }

    // ---- state ----
    static string FindOnPath(string exe, params string[] extra)
    {
        var dirs = (Environment.GetEnvironmentVariable("PATH") ?? "").Split(';').Concat(extra);
        foreach (var d in dirs)
        {
            try { var p = Path.Combine(d.Trim().Trim('"'), exe); if (d.Trim().Length > 0 && File.Exists(p)) return p; }
            catch { }
        }
        return null;
    }
    // The toolchain's Git, or one that is installed.
    string Git()
    {
        string own = Path.Combine(Toolchain, @"git\cmd\git.exe");
        if (File.Exists(own)) return own;
        string pf = Environment.GetFolderPath(Environment.SpecialFolder.ProgramFiles);
        return FindOnPath("git.exe", Path.Combine(pf, @"Git\cmd"));
    }
    // get-toolchain.ps1 marks each part it finished.
    public bool ToolchainReady()
    {
        return new[] { "llvm", "xwin", "cmake", "ninja", "git", "python", "msvc" }.All(d => File.Exists(Path.Combine(Toolchain, d, ".done")));
    }
    // The game needs the Visual C++ runtime at least as new as the one it's built with.
    public static bool RuntimeReady()
    {
        try
        {
            string dll = Path.Combine(Environment.SystemDirectory, "msvcp140_atomic_wait.dll");
            if (!File.Exists(dll)) return false;
            var v = FileVersionInfo.GetVersionInfo(dll);
            return v.FileMajorPart > 14 || v.FileMajorPart == 14 && v.FileMinorPart >= 52;
        }
        catch { return false; }
    }

    public bool GameReady() { return DiscReady() && UpdateReady(); }
    public bool UpdateReady() { return IsUpdate(UpdateFile); }
    public bool DiscReady() { return File.Exists(Xex) && Directory.Exists(Media) && XexSupported(Xex); }
    static bool IsUpdate(string path)
    {
        try
        {
            using (var f = File.OpenRead(path)) using (var sha = SHA1.Create())
                return f.Length < 1 << 24 && BitConverter.ToString(sha.ComputeHash(f)).Replace("-", "") == UpdateSha1;
        }
        catch { return false; }
    }
    static bool XexSupported(string path)
    {
        try
        {
            byte[] b = File.ReadAllBytes(path);
            if (b.Length < 16 || b[0] != 'X' || b[1] != 'E' || b[2] != 'X' || b[3] != '2') return false;
            int header = b[8] << 24 | b[9] << 16 | b[10] << 8 | b[11];
            if (header <= 0 || header >= b.Length) return false;
            using (var sha = SHA1.Create())
                return BitConverter.ToString(sha.ComputeHash(b, header, b.Length - header)).Replace("-", "") == XexImageSha1;
        }
        catch { return false; }
    }

    // ---- running things ----
    StreamWriter logFile;
    readonly object logLock = new object();
    public void Log(string line)
    {
        if (line == null) return;
        if (cli != null) cli.WriteLine(line);
        else if (Logged != null) Logged(line);
        // setup.log next to the setup, for reports.
        lock (logLock) try
        {
            if (logFile == null)
                logFile = new StreamWriter(Path.Combine(Here, "setup.log"), true) { AutoFlush = true };
            logFile.WriteLine(DateTime.Now.ToString("yyyy-MM-dd HH:mm:ss ") + line);
        }
        catch { }
    }

    // Runs a console program, its output going to the log; returns its exit code.
    int Run(string file, string args, string dir)
    {
        Log("> " + Path.GetFileName(file) + " " + args);
        var psi = new ProcessStartInfo(file, args)
        {
            UseShellExecute = false, CreateNoWindow = true, WorkingDirectory = dir,
            RedirectStandardOutput = true, RedirectStandardError = true
        };
        string git = Git();  // a Git installed by this run isn't on our PATH yet
        if (git != null) psi.EnvironmentVariables["PATH"] = Path.GetDirectoryName(git) + ";" + psi.EnvironmentVariables["PATH"];
        using (var p = new Process { StartInfo = psi })
        {
            p.OutputDataReceived += (s, e) => Log(e.Data);
            p.ErrorDataReceived += (s, e) => Log(e.Data);
            p.Start();
            p.BeginOutputReadLine(); p.BeginErrorReadLine();
            p.WaitForExit();
            return p.ExitCode;
        }
    }
    int RunScript(string script, string args)
    {
        return Run("powershell.exe", "-NoProfile -ExecutionPolicy Bypass -File \"" + Path.Combine(Repo, script) + "\" " + args, Repo);
    }
    // Runs a program as administrator (Windows asks); returns its exit code, or -1 if refused.
    int RunElevated(string file, string args)
    {
        Log("> " + Path.GetFileName(file) + " " + args + "   (as administrator)");
        try
        {
            using (var p = Process.Start(new ProcessStartInfo(file, args) { UseShellExecute = true, Verb = "runas" }))
            {
                p.WaitForExit();
                return p.ExitCode;
            }
        }
        catch (Win32Exception) { Log("Not allowed."); return -1; }
    }

    // ---- steps ----
    // What is wrong with the files the player chose, or null. id says which one: game or update.
    public string CheckFiles(string disc, string update, out string id)
    {
        id = "game";
        if (!DiscReady() && Directory.Exists(disc)) { string e = DiscFolder(disc); if (e != null) return e; }
        else if (!DiscReady() && !File.Exists(disc)) return "Choose your disc image (.iso) or the extracted disc folder.";
        id = "update";
        if (UpdateReady()) return null;
        if (!File.Exists(update)) return "Choose the title update (a file named TU_...).";
        return IsUpdatePackage(update) ? null : NotTheUpdate;
    }

    // Everything, from the files the player chose; they are checked before the long steps.
    public bool Build(string disc, string update)
    {
        string id, wrong = CheckFiles(disc, update, out id);
        if (wrong != null) return WrongInput(id, wrong);
        return InstallTools() && SetUp(disc, update);
    }

    bool InstallTools()
    {
        Step(0);
        LicenseDeclined = false;
        if (!ToolchainReady())
        {
            bool accepted = acceptMs;
            if (cli == null) accepted = AskLicense();
            if (!accepted) { LicenseDeclined = true; Log("The build tools need Microsoft's license accepted (" + MsLicense + ")."); return false; }
            // The script that fetches the toolchain is built into the setup; from <root>\tools it fills <root>\tools\toolchain.
            string script = Path.Combine(Root, @"tools\get-toolchain.ps1");
            Directory.CreateDirectory(Path.GetDirectoryName(script));
            using (var st = typeof(Setup).Assembly.GetManifestResourceStream("get-toolchain.ps1"))
            using (var f = File.Create(script)) st.CopyTo(f);
            Log("Downloading the build tools (about 1.6 GB)...");
            Progress(0.05, "Downloading the build tools (about 1.6 GB)");
            if (Run("powershell.exe", "-NoProfile -ExecutionPolicy Bypass -File \"" + script + "\" -AcceptMicrosoftLicense", Root) != 0 || !ToolchainReady())
                return false;
        }
        if (!RuntimeReady() && cli != null)
        {
            // Its installer needs administrator rights, which a setup step must not ask for.
            Log("The game needs the latest Microsoft Visual C++ runtime: install it from https://aka.ms/vc14/vc_redist.x64.exe, then set up again.");
            return false;
        }
        if (!RuntimeReady())
        {
            Log("Installing the Visual C++ runtime...");
            string redist = Path.Combine(Path.GetTempPath(), "vc_redist.x64.exe");
            try
            {
                ServicePointManager.SecurityProtocol = SecurityProtocolType.Tls12;
                using (var w = new WebClient()) w.DownloadFile("https://aka.ms/vc14/vc_redist.x64.exe", redist);
            }
            catch (Exception e) { Log("Couldn't download it: " + e.Message); return false; }
            int code = RunElevated(redist, "/install /passive /norestart");
            if (code != 0 && code != 3010 && code != 1638) { Log("The Visual C++ runtime installer stopped (" + code + ")."); return false; }
        }
        Log("Build tools are ready.");
        return true;
    }

    bool SetUp(string iso, string update)
    {
        Directory.CreateDirectory(Root);
        var drive = new DriveInfo(Path.GetPathRoot(Root));
        if (!File.Exists(GameExe) && drive.AvailableFreeSpace < NeededBytes)
            Log("Warning: " + drive.Name + " has " + (drive.AvailableFreeSpace >> 30) + " GB free; the setup needs about 20 GB.");

        // Source: without the window, the release's own tag, so the build matches the release.
        Step(1);
        Progress(0.30, "Getting the OneeChanZ source");
        string tag = "setup-v" + Version;
        if (!File.Exists(Path.Combine(Repo, "onechanz_manifest.toml")))
        {
            if (Directory.Exists(Repo) && Directory.EnumerateFileSystemEntries(Repo).Any())
            { Log(Repo + " exists but isn't the OneeChanZ source. Move it away or pick another folder."); return false; }
            Log("Downloading the OneeChanZ source...");
            if (Run(Git(), "clone " + (cli != null ? "--branch " + tag + " " : "") + RepoUrl + " \"" + Repo + "\"", Root) != 0) return false;
        }
        else if (cli != null && !InRepo)
        {
            Log("Updating the source to " + tag + "...");
            if (Run(Git(), "-C \"" + Repo + "\" fetch --tags --force origin", Root) != 0 ||
                Run(Git(), "-C \"" + Repo + "\" checkout --force " + tag, Root) != 0) return false;
        }
        else if (!InRepo)
        {
            Log("Updating the source...");
            if (Run(Git(), "-C \"" + Repo + "\" pull --ff-only", Root) != 0) Log("Couldn't update the source; building the one there.");
        }

        // SDK: every time, so an updated source's new patches get in (nothing to do takes seconds).
        Step(2);
        Progress(0.35, File.Exists(Sdk) ? "Updating the ReXGlue SDK" : "Building the ReXGlue SDK (first time, about 10 minutes)");
        DropMovedCache(Path.Combine(Root, @"tools\rexglue-src"));
        Log(File.Exists(Sdk) ? "Updating the ReXGlue SDK..." : "Building the ReXGlue SDK...");
        if (RunScript("build-sdk.ps1", "") != 0 || !File.Exists(Sdk)) return false;

        // Game files
        Step(3);
        Progress(0.55, "Checking your game files");
        if (!DiscReady() && !ExtractGame(iso)) return false;
        if (!UpdateReady() && !ExtractUpdate(update)) return false;

        // Game
        Step(4);
        Progress(0.62, "Building the game (first time, 10 to 30 minutes)");
        DropMovedCache(Repo);
        Log("Building the game...");
        if (RunScript("build.ps1", "relwithdebinfo") != 0 || !File.Exists(GameExe)) return false;

        string error = null;
        OnUi(() => error = SaveOptions());
        if (error != null) { Log(error); return false; }
        OnUi(() => { MarkDlc(); DlcChanged(); });
        Log("Ready: press Play.");
        return true;
    }

    const string NotTheUpdate = "That isn't the title update the port needs (Onechanbara Z Kagura, version 0.0.2.3).";
    // default.xexp itself, or a content package of this game that is an update (type 0xB0000).
    static bool IsUpdatePackage(string path) { return IsUpdate(path) || PackageName(path, 0xB0000) != null; }
    // The title update package holds default.xexp, which goes next to default.xex.
    bool ExtractUpdate(string package)
    {
        string temp = Path.Combine(Root, "_update"), file = package;
        if (!IsUpdate(package))
        {
            if (Directory.Exists(temp)) Directory.Delete(temp, true);
            Log("Extracting the title update...");
            if (Run(Sdk, "vfs dump \"" + package + "\" \"" + temp + "\"", Root) != 0) { Log("Couldn't read " + package + "."); return false; }
            file = Path.Combine(temp, "default.xexp");
        }
        bool ok = IsUpdate(file);
        if (ok) File.Copy(file, UpdateFile, true);
        else WrongInput("update", NotTheUpdate);
        if (Directory.Exists(temp)) Directory.Delete(temp, true);
        return ok;
    }
    // An extracted disc: the supported default.xex with the game's Sys folder. Says what is wrong, or null.
    static string DiscFolder(string dir)
    {
        string xex = Path.Combine(dir, "default.xex");
        if (!File.Exists(xex) || !Directory.Exists(Path.Combine(dir, "Sys")))
            return "There is no default.xex and Sys folder in it: is it the game disc?";
        return XexSupported(xex) ? null : "This isn't the supported release (Onechanbara Z Kagura, Xbox 360, title 445007F4).";
    }
    // A disc image is extracted; a folder with an extracted disc is copied.
    bool ExtractGame(string iso)
    {
        if (Directory.Exists(iso))
        {
            Log("Copying the game files...");
            TakeFiles(iso, false);
            return true;
        }
        string temp = Path.Combine(Root, "_disc");
        if (Directory.Exists(temp)) Directory.Delete(temp, true);
        Log("Extracting the disc image...");
        if (Run(Sdk, "vfs dump \"" + iso + "\" \"" + temp + "\"", Root) != 0) return false;
        string wrong = DiscFolder(temp);
        if (wrong != null) { Directory.Delete(temp, true); return WrongInput("game", wrong); }
        TakeFiles(temp, true);
        Directory.Delete(temp, true);
        Log("Game files are in " + GameDir + ".");
        return true;
    }
    // The disc's files into GameDir, default.xex last: DiscReady() goes by it, so a stopped copy starts over.
    void TakeFiles(string from, bool move)
    {
        Directory.CreateDirectory(GameDir);
        File.Delete(Xex);
        foreach (var e in Directory.GetFileSystemEntries(from))
        {
            string n = Path.GetFileName(e);
            if (n.Equals("default.xex", StringComparison.OrdinalIgnoreCase) || n.Equals("default.xexp", StringComparison.OrdinalIgnoreCase) ||
                n.StartsWith("$SystemUpdate", StringComparison.OrdinalIgnoreCase)) continue;
            string to = Path.Combine(GameDir, n);
            if (!Directory.Exists(e)) File.Copy(e, to, true);
            else if (move) MoveTree(e, to);
            else CopyTree(e, to);
        }
        File.Copy(Path.Combine(from, "default.xex"), Xex, true);
    }
    static void CopyTree(string from, string to)
    {
        Directory.CreateDirectory(to);
        foreach (var f in Directory.GetFiles(from)) File.Copy(f, Path.Combine(to, Path.GetFileName(f)), true);
        foreach (var d in Directory.GetDirectories(from)) CopyTree(d, Path.Combine(to, Path.GetFileName(d)));
    }
    // A CMake build folder remembers its source's path: after the whole folder moved, start it over.
    static void DropMovedCache(string src)
    {
        string build = Path.Combine(src, @"out\build\win-amd64"), cache = Path.Combine(build, "CMakeCache.txt");
        try
        {
            var home = File.Exists(cache) ? File.ReadLines(cache).FirstOrDefault(l => l.StartsWith("CMAKE_HOME_DIRECTORY:INTERNAL=")) : null;
            if (home == null) return;
            string was = Path.GetFullPath(home.Substring(home.IndexOf('=') + 1)).TrimEnd('\\');
            if (string.Equals(was, Path.GetFullPath(src).TrimEnd('\\'), StringComparison.OrdinalIgnoreCase)) return;
            File.Delete(cache);
            if (Directory.Exists(Path.Combine(build, "CMakeFiles"))) Directory.Delete(Path.Combine(build, "CMakeFiles"), true);
        }
        catch { }
    }
    static void MoveTree(string from, string to)
    {
        Directory.CreateDirectory(to);
        foreach (var f in Directory.GetFiles(from))
        {
            string dest = Path.Combine(to, Path.GetFileName(f));
            if (File.Exists(dest)) File.Delete(dest);
            File.Move(f, dest);
        }
        foreach (var d in Directory.GetDirectories(from)) MoveTree(d, Path.Combine(to, Path.GetFileName(d)));
    }

    // ---- DLC: the game's content packages (STFS), extracted for the game into
    // <game>\user\0000000000000000\445007F4\00000002\<package file name>, as the game's launcher does ----
    public readonly List<Package> Packages = new List<Package>();
    const uint TitleId = 0x445007F4;
    string ContentDir { get { return Path.Combine(Path.GetDirectoryName(GameExe), @"user\0000000000000000\445007F4\00000002"); } }
    string HeaderFile(string id) { return Path.Combine(Path.GetDirectoryName(ContentDir), @"Headers\00000002", id + ".header"); }

    // A marketplace content package of this game: its display name in the first language that has
    // one (this game's DLC names only the Japanese slot), or null. The game matches it against the
    // name in the package's info.txt.
    static string PackageName(string path, uint type = 2)  // 2: marketplace content
    {
        try
        {
            var b = new byte[0x411 + 9 * 256];
            using (var f = File.OpenRead(path))
            {
                if (f.Length < b.Length || f.Read(b, 0, b.Length) != b.Length) return null;
            }
            string magic = Encoding.ASCII.GetString(b, 0, 4);
            if (magic != "LIVE" && magic != "PIRS" && magic != "CON ") return null;
            Func<int, uint> be32 = o => (uint)(b[o] << 24 | b[o + 1] << 16 | b[o + 2] << 8 | b[o + 3]);
            if (be32(0x360) != TitleId || be32(0x344) != type) return null;
            for (int l = 0; l < 9; l++)
            {
                string name = Encoding.BigEndianUnicode.GetString(b, 0x411 + l * 256, 256);
                int nul = name.IndexOf('\0');
                name = (nul >= 0 ? name.Substring(0, nul) : name).Trim();
                if (name.Length > 0) return name;
            }
            return "";
        }
        catch { return null; }
    }

    public void ScanDlc(string dir)
    {
        Packages.Clear();
        if (dir.Length > 0 && Directory.Exists(dir))
        {
            foreach (var f in Directory.EnumerateFiles(dir, "*", SearchOption.AllDirectories))
            {
                string name = PackageName(f);
                if (name != null && !Packages.Any(k => Path.GetFileName(k.File) == Path.GetFileName(f)))
                    Packages.Add(new Package { File = f, Name = name.Length > 0 ? name : Path.GetFileName(f), Display = name });
            }
        }
        MarkDlc();
    }
    void MarkDlc()
    {
        foreach (var k in Packages)
        {
            string id = Path.GetFileName(k.File);
            // Installed with its header: an install from before the header was written gets redone.
            k.State = Directory.Exists(Path.Combine(ContentDir, id)) && File.Exists(HeaderFile(id)) ? DlcState.Installed : DlcState.New;
        }
        Packages.Sort((a, b) => string.Compare(a.Name, b.Name, StringComparison.OrdinalIgnoreCase));
    }

    public bool InstallDlc()
    {
        var todo = Packages.Where(k => k.State == DlcState.New).ToList();
        Directory.CreateDirectory(ContentDir);
        foreach (var k in todo)
        {
            Log("Installing " + k.Name + "...");
            string dest = Path.Combine(ContentDir, Path.GetFileName(k.File));
            if (Run(Sdk, "vfs dump \"" + k.File + "\" \"" + dest + "\"", Root) != 0)
            {
                try { if (Directory.Exists(dest)) Directory.Delete(dest, true); } catch { }
                OnUi(() => { MarkDlc(); DlcChanged(); });
                return false;
            }
            WriteHeader(k);
        }
        OnUi(() => { MarkDlc(); DlcChanged(); });
        Log("DLC installed.");
        return true;
    }

    // The content header the game's content list reads (XCONTENT_AGGREGATE_DATA, big endian): without
    // it the list names the package by its file name and the game ignores it.
    void WriteHeader(Package k)
    {
        string id = Path.GetFileName(k.File);
        var h = new byte[0x148];
        Action<int, uint> put32 = (o, v) => { h[o] = (byte)(v >> 24); h[o + 1] = (byte)(v >> 16); h[o + 2] = (byte)(v >> 8); h[o + 3] = (byte)v; };
        put32(0, 1);  // device: the hard drive
        put32(4, 2);  // marketplace content
        byte[] name = Encoding.BigEndianUnicode.GetBytes(k.Display ?? "");
        Array.Copy(name, 0, h, 8, Math.Min(name.Length, 254));
        byte[] file = Encoding.ASCII.GetBytes(id);
        Array.Copy(file, 0, h, 0x108, Math.Min(file.Length, 42));
        put32(0x140, TitleId);  // xuid at 0x138 stays 0
        Directory.CreateDirectory(Path.GetDirectoryName(HeaderFile(id)));
        File.WriteAllBytes(HeaderFile(id), h);
    }

    // ---- options (onechanz.toml next to the game) ----
    void LoadOptions()
    {
        var lines = File.Exists(ConfigFile) ? File.ReadAllLines(ConfigFile).ToList() : new List<string>();
        var o = Options;
        int s, a, v;
        double blur;
        if (!int.TryParse(Get(lines, "gpu", "resolution_scale_x"), out s)) s = 2;
        if (!int.TryParse(Get(lines, "gpu", "anisotropic_override"), out a)) a = 5;
        o.Scale = Math.Max(1, Math.Min(3, s));
        o.Filter = Math.Max(-1, Math.Min(5, a));
        o.Mips = Get(lines, "gpu.xenos", "generate_missing_mips") != "false";
        o.Blur = double.TryParse(Get(lines, "gpu.xenos", "texture_lod_bias"), System.Globalization.NumberStyles.Float,
                                 System.Globalization.CultureInfo.InvariantCulture, out blur) ? (int)Math.Round(Math.Max(0, Math.Min(4, blur)) * 10) : 22;
        string fx = Get(lines, "gpu.xenos", "present_effect");
        o.FsrSharp = int.TryParse(Get(lines, "gpu.xenos", "present_fsr_sharpness_reduction"), out v)
            ? (100 - Math.Min(200, Math.Max(0, v)) / 2 + 5) / 10 * 10 : 90;
        o.CasSharp = int.TryParse(Get(lines, "gpu.xenos", "present_cas_sharpness"), out v) ? (Math.Min(100, Math.Max(0, v)) + 5) / 10 * 10 : 0;
        o.Upscale = fx == "fsr" ? 1 : fx == "cas" ? 2 : 0;
        string fxaa = Get(lines, "gpu.xenos", "swap_post_effect");
        o.Aa = fxaa == "fxaa" ? 1 : fxaa == "fxaa_extreme" ? 2 : 0;
        o.Vsync = Get(lines, "gpu", "vsync") != "false";
        o.Fullscreen = Get(lines, "ui", "fullscreen") != "false";
        o.Monitor = int.TryParse(Get(lines, "ui", "monitor"), out v) ? Math.Max(0, Math.Min(16, v)) : 0;
        o.MuteBack = Get(lines, "apu", "mute_unfocused") == "true";
        o.English = Get(lines, "onechanz", "english") != "false";
        o.Spacing = Get(lines, "onechanz", "proportional_text") != "false";
        o.Keyboard = Get(lines, "hid", "mnk_mode") == "true";
        o.Coop = Get(lines, "hid", "mnk_own_user") == "true";
        o.Launcher = Get(lines, "onechanz", "show_launcher") != "false";
        o.SkipIntro = Get(lines, "onechanz", "skip_intro") == "true";
        o.Fov = int.TryParse(Get(lines, "onechanz", "fov_scale"), out v) ? Math.Max(50, Math.Min(150, v)) : 100;
        o.Controls.Load(key => Get(lines, Section(key), key), o.Keyboard);
    }
    // Writes the options; returns an error message or null.
    public string SaveOptions()
    {
        try
        {
            if (!File.Exists(GameExe)) return null;
            if (Collect != null) Collect();
            var o = Options;
            string template = Path.Combine(Repo, @"config\onechanz.toml");
            var lines = File.Exists(ConfigFile) ? File.ReadAllLines(ConfigFile).ToList()
                      : File.Exists(template) ? File.ReadAllLines(template).ToList() : new List<string>();
            Set(lines, "gpu", "resolution_scale_x", o.Scale.ToString());
            Set(lines, "gpu", "resolution_scale_y", o.Scale.ToString());
            Set(lines, "gpu", "anisotropic_override", o.Filter.ToString());
            Set(lines, "gpu", "vsync", o.Vsync ? "true" : "false");
            Set(lines, "gpu.xenos", "generate_missing_mips", o.Mips ? "true" : "false");
            Set(lines, "gpu.xenos", "texture_lod_bias", (o.Blur / 10.0).ToString("0.0", System.Globalization.CultureInfo.InvariantCulture));
            Set(lines, "gpu.xenos", "present_effect", "'" + new[] { "bilinear", "fsr", "cas" }[o.Upscale] + "'");
            Set(lines, "gpu.xenos", "present_fsr_sharpness_reduction", ((100 - o.FsrSharp) * 2).ToString());
            Set(lines, "gpu.xenos", "present_cas_sharpness", o.CasSharp.ToString());
            Set(lines, "gpu.xenos", "swap_post_effect", "'" + new[] { "none", "fxaa", "fxaa_extreme" }[o.Aa] + "'");
            Set(lines, "ui", "fullscreen", o.Fullscreen ? "true" : "false");
            Set(lines, "ui", "monitor", o.Monitor.ToString());
            Set(lines, "apu", "mute_unfocused", o.MuteBack ? "true" : "false");
            Set(lines, "onechanz", "english", o.English ? "true" : "false");
            Set(lines, "onechanz", "proportional_text", o.Spacing ? "true" : "false");
            Set(lines, "onechanz", "show_launcher", o.Launcher ? "true" : "false");
            Set(lines, "onechanz", "skip_intro", o.SkipIntro ? "true" : "false");
            Set(lines, "onechanz", "fov_scale", o.Fov.ToString());
            Set(lines, "hid", "mnk_mode", o.Keyboard ? "true" : "false");
            Set(lines, "hid", "mnk_own_user", o.Coop ? "true" : "false");
            o.Controls.Save((key, value) => Set(lines, Section(key), key, value));
            Set(lines, "title", "game_root", "'" + GameDir.Replace('\\', '/') + "'");
            File.WriteAllLines(ConfigFile, lines, new UTF8Encoding(false));
            return null;
        }
        catch (Exception e) { return "Couldn't save the options: " + e.Message; }
    }
    // [section] bounds in a TOML file: the header line and the line after the section.
    static int FindSection(List<string> lines, string section, out int end)
    {
        int start = -1; end = lines.Count;
        for (int i = 0; i < lines.Count; i++)
        {
            string t = lines[i].Trim();
            if (!t.StartsWith("[")) continue;
            if (start >= 0) { end = i; break; }
            if (t == "[" + section + "]") start = i;
        }
        return start;
    }
    static int FindKey(List<string> lines, string section, string key)
    {
        int end, start = FindSection(lines, section, out end);
        if (start < 0) return -1;
        for (int i = start + 1; i < end; i++)
        {
            string t = lines[i].Trim();
            if (t.StartsWith(key) && t.Substring(key.Length).TrimStart().StartsWith("=")) return i;
        }
        return -1;
    }
    // The Controls tab's settings are the SDK's, except for the mouse camera, which is the port's.
    static string Section(string key) { return key.StartsWith("mouse_") ? "onechanz" : "hid"; }
    static string Get(List<string> lines, string section, string key)
    {
        int i = FindKey(lines, section, key);
        if (i < 0) return null;
        string v = lines[i].Substring(lines[i].IndexOf('=') + 1).Trim();
        int hash = v.IndexOf(" #");
        if (hash >= 0) v = v.Substring(0, hash).Trim();
        return v.Trim('\'', '"');
    }
    static void Set(List<string> lines, string section, string key, string value)
    {
        int i = FindKey(lines, section, key);
        if (i >= 0)
        {
            string indent = lines[i].Substring(0, lines[i].Length - lines[i].TrimStart().Length);
            lines[i] = indent + key + " = " + value;
            return;
        }
        int end, start = FindSection(lines, section, out end);
        if (start < 0) { lines.Add(""); lines.Add("[" + section + "]"); lines.Add(key + " = " + value); return; }
        string ind = lines[start].Substring(0, lines[start].Length - lines[start].TrimStart().Length);
        lines.Insert(start + 1, ind + key + " = " + value);
    }

    // ---- the game ----
    public void Play()
    {
        string error = SaveOptions();
        if (error != null) { Log(error); return; }
        Launch("--play");
    }
    // The copies of the saves the game makes as it starts (src/save_backup.cpp).
    public void OpenBackups()
    {
        string folder = Path.Combine(Path.GetDirectoryName(GameExe), @"user\backups");
        try { Directory.CreateDirectory(folder); Process.Start(folder); }
        catch (Exception e) { Log("Couldn't open " + folder + ": " + e.Message); }
    }
    // OneeChanZ.lnk on the desktop: the game with its launcher, with the game's icon.
    public void MakeShortcut()
    {
        string error = SaveOptions();
        if (error != null) { Log(error); return; }
        try
        {
            string lnk = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.DesktopDirectory), "OneeChanZ.lnk");
            object shell = Activator.CreateInstance(Type.GetTypeFromProgID("WScript.Shell"));
            object link = shell.GetType().InvokeMember("CreateShortcut", System.Reflection.BindingFlags.InvokeMethod, null, shell, new object[] { lnk });
            Action<string, object> set = (name, value) =>
                link.GetType().InvokeMember(name, System.Reflection.BindingFlags.SetProperty, null, link, new[] { value });
            set("TargetPath", GameExe);
            set("WorkingDirectory", Path.GetDirectoryName(GameExe));
            set("IconLocation", GameExe + ",0");
            set("Description", "Onechanbara Z Kagura (OneeChanZ)");
            link.GetType().InvokeMember("Save", System.Reflection.BindingFlags.InvokeMethod, null, link, null);
            Log("Shortcut created: " + lnk);
        }
        catch (Exception e) { Log("Couldn't create the shortcut: " + e.Message); }
    }
    public void Launch(string args)
    {
        try { Process.Start(new ProcessStartInfo(GameExe, args) { WorkingDirectory = Path.GetDirectoryName(GameExe) }); }
        catch (Exception e) { Log("Couldn't start the game: " + e.Message); }
    }
}
