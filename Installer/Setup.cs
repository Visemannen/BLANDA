// Copyright 2026 Wiseman. SPDX-License-Identifier: AGPL-3.0-only
// Private x64 file transaction for the Inno Setup wizard. No UI.
using System;
using System.IO;
using System.Reflection;
using System.Runtime.InteropServices;
using Microsoft.Win32.SafeHandles;
using System.Security.Cryptography;

[assembly: AssemblyTitle("BLANDA VST\u00AE 3 Installer")]
[assembly: AssemblyProduct("BLANDA")]
[assembly: AssemblyCompany("Wiseman")]

internal static class BlandaSetup
{
    const string Plugin = "BLANDA.vst3";
    const string PreviewName = "BLANDA 2.0.vst3";
    const string Preview = "Preview";
    const string Archive = "BLANDA Backups";
    static readonly Version Current = new Version(Package.Number);
    static readonly string Digest = ReadText("digest").Trim();
    static readonly StringComparer Paths = StringComparer.OrdinalIgnoreCase;

    // Retain the SHA-256 of every shipped x64 module. Never execute an installed DLL.
    static string Identify(string hash)
    {
        if (hash == Digest) return Package.Number;
        switch (hash)
        {
            case "6D4173E1919E397CBBB8C30D09FE9C938DF53BA48277CA0537D19DE3EB78BD0E":
            case "7A6DDA73B371FBF4857EC5D9B9778B4D18496B66B233303A099D8229E92D7456":
            case "08B575423735CE9CD613AA966825080F0AA0F7F6C660B44E1632FB7BA7C52585":
            case "C79F0A0C0DF1A208AC806402028A5CA8C429A3CA517AFA051A539B614EA4AB2C":
            case "72F67DE7110FC5A1A22DDBC9E5638B100F1C635502D97CF333C3DBE477DC483C":
            case "E1CFDC10B6B3BBA19E20AE3A6D92E0DC2E7BBDD93173BF8C5137A61180FF2338":
            case "12C678BC1692AE05E0B09AE40A526B380BFD56CAF558B23529C0EBAF8B9A3A4F":
            case "8B97C4535057CCFF55B457FFEEF1BE16B573E06F7C38AB423A22765BB9CB924A":
            case "83C90B7A1FF5C948E8C23983117F3D461EEC9A4EDB63E8914D3A44B1A727BF33":
            case "C9921849497CF805C718F24C7A64EA2D178D31FE9E46657AF4EB48E93BAAEDFA":
            case "077E288E4F125861878A1E4D75D3EFFEB4B69ED56F43C604E024DEC79CD6CD26":
            case "EDE93F7CC2530F72F300A9874B4C0089CE57FE927B4BC84FC89819D4FDD3CB00": return "2.0";
            case "0547F819C729E2002E163C3D3F46840F4C138518E36297F607DCEA5A3C954DD8": return "1.1";
            default: throw new IOException("Unrecognised or newer BLANDA file. Setup will not change it. Use the matching installer or move the old copy outside all scan folders first.");
        }
    }

    [StructLayout(LayoutKind.Sequential)]
    struct FileIdentity
    {
        public uint Attributes, CreatedLo, CreatedHi, AccessLo, AccessHi, WriteLo, WriteHi;
        public uint Volume, SizeHi, SizeLo, Links, IndexHi, IndexLo;
    }

    [DllImport("kernel32.dll", SetLastError = true)]
    static extern bool GetFileInformationByHandle(SafeFileHandle file, out FileIdentity info);

    // Check each component before opening its child. Missing and inaccessible are different.
    static bool CheckPath(string path, bool optional = false)
    {
        string root = Path.GetPathRoot(path);
        if (root.Length != 3 || new DriveInfo(root).DriveType != DriveType.Fixed || Path.GetFullPath(path) != path)
            throw new IOException("BLANDA needs a local installation folder.");
        string part = root;
        foreach (string name in path.Substring(root.Length).Split(Path.DirectorySeparatorChar))
        {
            part = Path.Combine(part, name);
            FileAttributes attr;
            try { attr = File.GetAttributes(part); }
            catch (FileNotFoundException) { if (optional) return false; throw; }
            catch (DirectoryNotFoundException) { if (optional) return false; throw; }
            if ((attr & FileAttributes.ReparsePoint) != 0 ||
                (part != path && (attr & FileAttributes.Directory) == 0))
                throw new IOException("Check this BLANDA location. Setup cannot use a link or redirected folder: " + part);
        }
        return true;
    }

    static void EnsureFolder(string path)
    {
        if (!CheckPath(path, true)) Directory.CreateDirectory(path);
        CheckPath(path);
        if (!Directory.Exists(path)) throw new IOException("A folder is required at " + path);
    }

    static string Hash(string path)
    {
        CheckPath(path);
        using (var file = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.None))
        using (var sha = SHA256.Create())
        {
            FileIdentity info;
            if (!GetFileInformationByHandle(file.SafeFileHandle, out info) || info.Links != 1 ||
                (info.Attributes & 0x410) != 0)
                throw new IOException("BLANDA needs a single local file. Check " + path);
            return BitConverter.ToString(sha.ComputeHash(file)).Replace("-", "");
        }
    }

    static Stream Resource(string name)
    {
        Stream result = typeof(BlandaSetup).Assembly.GetManifestResourceStream(name);
        if (result == null) throw new IOException("The installer is incomplete.");
        return result;
    }

    static string ReadText(string name)
    {
        using (var reader = new StreamReader(Resource(name)))
            return reader.ReadToEnd().Replace("\r\n", "\n").Replace("\n", Environment.NewLine);
    }

    internal sealed class Plan
    {
        internal string Common, UserVst, Target, Old, Fingerprint, Version, Action;
        internal bool Bundle;
        internal bool CanRemove { get { return !Bundle && Old != null && Paths.Equals(Old, Target) && Version != "1.1"; } }
    }

    static string Inspect(string path, bool bundle, out string version)
    {
        CheckPath(path);
        if (!bundle)
        {
            string digest = Hash(path);
            version = Identify(digest);
            return digest;
        }
        // Only migrate an intact, recognised two-file Windows bundle.
        string contents = Path.Combine(path, "Contents");
        string code = Path.Combine(contents, "x86_64-win");
        string data = Path.Combine(contents, "Resources");
        foreach (string dir in new[] { contents, code, data }) CheckPath(dir);
        if (Directory.GetFileSystemEntries(path).Length != 1 || Directory.GetFileSystemEntries(contents).Length != 2 ||
            Directory.GetFileSystemEntries(code).Length != 1 || Directory.GetFileSystemEntries(data).Length != 1)
            throw new IOException("This bundle contains extra files. Move it to a safe place outside your scan folders first.");
        string binary = Hash(Path.Combine(code, Path.GetFileName(path)));
        string metadata = Hash(Path.Combine(data, "moduleinfo.json"));
        // Only this exact preview bundle can migrate under its versioned name.
        if (Paths.Equals(Path.GetFileName(path), PreviewName))
        {
            if (binary != "F029033FFBD888905AA2DE236B91F326FA2EE625ADE3FD86D180E9AC919D4760" ||
                metadata != "AFF99B3D1BAAB2E8A41FC69D143DFF00E823BF79EF5188069736594425376FA7")
                throw new IOException("This copy does not match the known preview. Setup left it in place. Check " + path);
            version = Preview;
            return binary + metadata;
        }
        version = Identify(binary);
        // Previous single-file releases do not automatically qualify as bundles.
        if (version != "1.1" && binary != Digest)
            throw new IOException("Unverified BLANDA bundle. Setup will leave this folder in place.");
        if (metadata != (version == "1.1" ? "4C0AA1AEDDE29418403EE0990972F5513503FD68020E51553126639B146074D1"
                                         : "75CA3271D2B8D00A2D278E13A9E3951E322311BE19827315F2BBEFDBAAF085B6"))
            throw new IOException("Unrecognised bundle information. Setup will not change this folder.");
        return binary + metadata;
    }

    internal static Plan Scan(string common, string userVst)
    {
        CheckPath(common);
        string vst = Path.Combine(common, "VST3");
        var plan = new Plan { Common = common, UserVst = userVst, Target = Path.Combine(vst, Plugin), Action = "Install" };
        if (CheckPath(userVst, true) && Directory.GetFileSystemEntries(userVst, "BLANDA*.vst3").Length != 0)
            throw new IOException("A user installation exists in " + userVst + ". Move it outside the scan folders first.");
        if (!CheckPath(vst, true)) return plan;
        foreach (var path in Directory.GetFileSystemEntries(vst, "BLANDA*.vst3"))
        {
            if (plan.Old != null) throw new IOException("Multiple BLANDA copies found. Keep just one in the scan folders before continuing.");
            string name = Path.GetFileName(path);
            if (!Paths.Equals(name, Plugin) && !Paths.Equals(name, "BLANDA 1.1.vst3") && !Paths.Equals(name, PreviewName))
                throw new IOException("A separate or development copy exists at " + path + ". Back it up outside your scan folders before continuing.");
            plan.Old = path;
            CheckPath(path);
            plan.Bundle = Directory.Exists(path);
            plan.Fingerprint = Inspect(path, plan.Bundle, out plan.Version);
            if (plan.Version == Preview)
            {
                plan.Action = "Upgrade";
                continue;
            }
            if (!Paths.Equals(name, Plugin) && plan.Version != "1.1")
                throw new IOException("Unexpected plug-in name. No changes were made.");
            Version installed = new Version(plan.Version);
            if (installed > Current) throw new IOException("A newer BLANDA is installed. Downgrades are blocked.");
            plan.Action = installed == Current ? "Reinstall" : "Update";
        }
        return plan;
    }

    static void Recheck(Plan plan)
    {
        Plan now = Scan(plan.Common, plan.UserVst);
        if (now.Old != plan.Old || now.Fingerprint != plan.Fingerprint || now.Target != plan.Target ||
            now.Action != plan.Action || now.Bundle != plan.Bundle)
            throw new IOException("The installation changed. Close the host and restart setup.");
    }

    static string ReserveBackup(Plan plan)
    {
        string root = Path.Combine(plan.Common, Archive);
        EnsureFolder(root);
        string dir = Path.Combine(root, plan.Version + " - " + DateTime.UtcNow.ToString("yyyyMMdd-HHmmss") +
            "-" + Guid.NewGuid().ToString("N"));
        EnsureFolder(dir);
        return Path.Combine(dir, Path.GetFileName(plan.Old));
    }

    static void Move(string from, string to, bool bundle)
    {
        if (bundle) Directory.Move(from, to);
        else File.Move(from, to);
    }

    // Bind the user's choice to the exact installation that was displayed.
    static string Identity(Plan plan)
    {
        if (plan.Old == null) return "fresh";
        return (plan.Bundle ? "B" : "F") +
            (Paths.Equals(plan.Old, plan.Target) ? "0" :
             Paths.Equals(Path.GetFileName(plan.Old), PreviewName) ? "2" : "1") + plan.Fingerprint;
    }

    static void Discard(string old, bool bundle, string fingerprint)
    {
        string version;
        if (Inspect(old, bundle, out version) != fingerprint)
            throw new IOException("Recovery data changed. Kept " + old);
        if (bundle)
        {
            // Never recursively delete a folder, even after checking its contents.
            string contents = Path.Combine(old, "Contents");
            string code = Path.Combine(contents, "x86_64-win");
            string data = Path.Combine(contents, "Resources");
            File.Delete(Path.Combine(code, Path.GetFileName(old)));
            File.Delete(Path.Combine(data, "moduleinfo.json"));
            Directory.Delete(code);
            Directory.Delete(data);
            Directory.Delete(contents);
            Directory.Delete(old);
        }
        else File.Delete(old);
        Directory.Delete(Path.GetDirectoryName(old));
    }

    static void VerifyPair(string target, string saved, bool bundle, string fingerprint)
    {
        if (Hash(target) != Digest)
            throw new IOException("The installed BLANDA file changed. Check " + target);
        string version;
        if (saved != "" && Inspect(saved, bundle, out version) != fingerprint)
            throw new IOException("The previous version changed. Check " + saved);
    }

    // During the transaction the old module must be recoverable even for No.
    // The short-lived holding directory is outside VST3 and never in BLANDA Backups.
    static string Apply(Plan plan, bool keep)
    {
        Recheck(plan);
        string vst = Path.GetDirectoryName(plan.Target);
        EnsureFolder(vst);
        string stage = Path.Combine(vst, "." + Guid.NewGuid().ToString("N") + ".tmp");
        bool staged = false;
        try
        {
            using (Stream input = Resource("instrument"))
            using (var file = new FileStream(stage, FileMode.CreateNew, FileAccess.Write, FileShare.None))
            {
                staged = true;
                input.CopyTo(file);
                file.Flush(true);
            }
            if (Hash(stage) != Digest) throw new IOException("Integrity check failed. Download a fresh copy.");
            Recheck(plan);
            if (plan.Old == null)
            {
                File.Move(stage, plan.Target);
                staged = false;
                VerifyPair(plan.Target, "", false, "");
                return "";
            }

            string saved;
            if (keep) saved = ReserveBackup(plan);
            else
            {
                string temp = Path.Combine(plan.Common, ".blanda-" + Guid.NewGuid().ToString("N") + ".tmp");
                EnsureFolder(temp);
                saved = Path.Combine(temp, Path.GetFileName(plan.Old));
            }

            if (!plan.Bundle && Paths.Equals(plan.Old, plan.Target))
            {
                try
                {
                    if (keep)
                    {
                        File.Copy(plan.Old, saved, false);
                    }
                    Recheck(plan);
                    CheckPath(Path.GetDirectoryName(saved));
                    if (keep && Hash(saved) != plan.Fingerprint) throw new IOException("Backup verification failed.");
                    File.Replace(stage, plan.Target, keep ? null : saved);
                }
                catch
                {
                    if (!File.Exists(saved)) Directory.Delete(Path.GetDirectoryName(saved));
                    throw;
                }
            }
            else
            {
                Recheck(plan);
                CheckPath(Path.GetDirectoryName(saved));
                Move(plan.Old, saved, plan.Bundle);
                try
                {
                    string version;
                    if (Inspect(saved, plan.Bundle, out version) != plan.Fingerprint)
                        throw new IOException("Previous module verification failed.");
                    if (Scan(plan.Common, plan.UserVst).Old != null)
                        throw new IOException("Another installation appeared. Please restart setup.");
                    File.Move(stage, plan.Target);
                }
                catch
                {
                    try
                    {
                        string version;
                        if (Inspect(saved, plan.Bundle, out version) != plan.Fingerprint)
                            throw new IOException("The previous version changed.");
                        CheckPath(vst);
                        Move(saved, plan.Old, plan.Bundle);
                        Directory.Delete(Path.GetDirectoryName(saved));
                    }
                    catch (Exception ex) { throw new IOException("Check the previous copy at " + saved, ex); }
                    throw;
                }
            }
            staged = false;
            try { VerifyPair(plan.Target, saved, plan.Bundle, plan.Fingerprint); }
            catch (Exception ex)
            {
                throw new IOException(ex.Message + " Recovery files were kept at " + saved, ex);
            }
            return saved;
        }
        finally { if (staged) File.Delete(stage); }
    }

    static void Finish(string common, string userVst, string id, string saved, bool undo, bool verifyOnly = false)
    {
        string target = Path.Combine(common, "VST3", Plugin);
        if (undo)
        {
            var current = Scan(common, userVst);
            if (!current.CanRemove || current.Fingerprint != Digest)
                throw new IOException("Installation changed. Check the previous copy at " + saved);
        }
        if (id == "fresh")
        {
            VerifyPair(target, "", false, "");
            if (undo) File.Delete(target);
            return;
        }
        string name = id[1] == '0' ? Plugin : id[1] == '1' ? "BLANDA 1.1.vst3" : PreviewName;
        bool bundle = id[0] == 'B';
        string parent = Path.GetDirectoryName(saved);
        string root = Path.GetDirectoryName(parent);
        string archive = Path.Combine(common, Archive);
        bool keep = Paths.Equals(root, archive);
        Guid token;
        string folder = Path.GetFileName(parent);
        if (Path.GetFullPath(saved) != saved || !Paths.Equals(Path.GetFileName(saved), name) ||
            (!keep && (!Paths.Equals(root, common) || !folder.StartsWith(".blanda-") ||
              !folder.EndsWith(".tmp") || folder.Length != 44 ||
              !Guid.TryParseExact(folder.Substring(8, 32), "N", out token))))
            throw new IOException("Unexpected recovery location.");
        CheckPath(common);
        CheckPath(root);
        CheckPath(parent);
        if (!undo)
        {
            VerifyPair(target, saved, bundle, id.Substring(2));
            if (!verifyOnly && !keep) Discard(saved, bundle, id.Substring(2));
            return;
        }
        string original = Path.Combine(Path.GetDirectoryName(target), name);
        VerifyPair(target, saved, bundle, id.Substring(2));
        if (!bundle && Paths.Equals(original, target)) File.Replace(saved, target, null);
        else
        {
            string pending = target + "." + Guid.NewGuid().ToString("N") + ".tmp";
            File.Move(target, pending);
            try { Move(saved, original, bundle); }
            catch { File.Move(pending, target); throw; }
            if (Hash(pending) != Digest) throw new IOException("Check " + pending);
            File.Delete(pending);
        }
        Directory.Delete(parent);
    }

    static int Main(string[] args)
    {
        string common = Environment.GetFolderPath(Environment.SpecialFolder.CommonProgramFiles);
        string user = Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData);
        string userVst = Path.Combine(user, "Programs", "Common", "VST3");
        string result = typeof(BlandaSetup).Assembly.Location + ".txt";
        try
        {
            if (!Environment.Is64BitProcess || String.IsNullOrEmpty(common) || String.IsNullOrEmpty(user))
                throw new IOException("Windows x64 and standard program folders are required.");
            if (args.Length == 3 && (args[0] == "finish" || args[0] == "undo" || args[0] == "verify"))
            {
                Finish(common, userVst, args[1], args[2], args[0] == "undo", args[0] == "verify");
                return 0;
            }
            if (args.Length == 1 && args[0] == "scan")
            {
                CheckPath(common);
                foreach (string item in Directory.GetFileSystemEntries(common, ".blanda-*.tmp"))
                {
                    Guid token;
                    string folder = Path.GetFileName(item);
                    if (folder.Length == 44 && Guid.TryParseExact(folder.Substring(8, 32), "N", out token))
                        throw new IOException("An earlier setup left recovery files. Check this location before continuing: " + item);
                }
            }
            Plan plan = Scan(common, userVst);
            string id = Identity(plan);
            string answer;
            if (args.Length == 1 && args[0] == "scan")
                answer = id + "\r\n" + plan.Action + "\r\n" + (plan.Version ?? "new");
            else
            {
                if (args.Length != 2 || id != args[1])
                    throw new IOException("The installation changed. Go back to Welcome and check again.");
                if (args[0] == "check") return 0;
                if (plan.Old == null ? args[0] != "fresh" : (args[0] != "yes" && args[0] != "no"))
                    throw new IOException("Choose Yes or No before replacing BLANDA.");
                answer = Apply(plan, args[0] == "yes");
            }
            try { File.WriteAllText(result, answer, System.Text.Encoding.UTF8); }
            catch
            {
                if (args[0] != "scan") Finish(common, userVst, id, answer, true);
                throw;
            }
            return 0;
        }
        catch (Exception ex)
        {
            int code = ex.HResult & 0xffff;
            string message = code == 32 || code == 33 ?
                "BLANDA is in use. Close your audio host and try again." : ex.Message;
            File.WriteAllText(result, message.Replace('\r',' ').Replace('\n',' '), System.Text.Encoding.UTF8);
            return 1;
        }
    }
}
