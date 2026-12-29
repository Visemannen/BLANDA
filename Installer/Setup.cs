// Copyright 2026 Wiseman. SPDX-License-Identifier: AGPL-3.0-only
// Windows x64 single-file installer and maintenance tool.
using System;
using System.IO;
using System.Drawing;
using System.Reflection;
using System.Security.Cryptography;
using System.Windows.Forms;

[assembly: AssemblyTitle("BLANDA VST3 Installer")]
[assembly: AssemblyProduct("BLANDA")]
[assembly: AssemblyCompany("Wiseman")]
[assembly: AssemblyCopyright("Copyright 2026 Wiseman")]

internal static class BlandaSetup
{
    const string Title = "BLANDA " + Package.Number + "  |  VST3 for Windows x64";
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
            case "8B97C4535057CCFF55B457FFEEF1BE16B573E06F7C38AB423A22765BB9CB924A":
            case "83C90B7A1FF5C948E8C23983117F3D461EEC9A4EDB63E8914D3A44B1A727BF33":
            case "C9921849497CF805C718F24C7A64EA2D178D31FE9E46657AF4EB48E93BAAEDFA":
            case "077E288E4F125861878A1E4D75D3EFFEB4B69ED56F43C604E024DEC79CD6CD26":
            case "EDE93F7CC2530F72F300A9874B4C0089CE57FE927B4BC84FC89819D4FDD3CB00": return "2.0";
            case "0547F819C729E2002E163C3D3F46840F4C138518E36297F607DCEA5A3C954DD8": return "1.1";
            default: throw new IOException("Unrecognised or newer BLANDA file. Setup will not change it. Use the matching installer or move the old copy outside all scan folders first.");
        }
    }

    static void CheckPath(string path)
    {
        if ((File.GetAttributes(path) & FileAttributes.ReparsePoint) != 0)
            throw new IOException("Setup cannot change a linked file or folder. Please check " + path);
    }

    static string Hash(string path)
    {
        CheckPath(path);
        using (var file = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.None))
        using (var sha = SHA256.Create())
            return BitConverter.ToString(sha.ComputeHash(file)).Replace("-", "");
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
        if (Directory.Exists(userVst) && Directory.GetFileSystemEntries(userVst, "BLANDA*.vst3").Length != 0)
            throw new IOException("A user installation exists in " + userVst + ". Move it outside the scan folders first.");
        if (!Directory.Exists(vst)) return plan;
        CheckPath(vst);
        foreach (var path in Directory.GetFileSystemEntries(vst, "BLANDA*.vst3"))
        {
            if (plan.Old != null) throw new IOException("Multiple BLANDA copies found. Keep just one in the scan folders before continuing.");
            string name = Path.GetFileName(path);
            if (!Paths.Equals(name, Plugin) && !Paths.Equals(name, "BLANDA 1.1.vst3") && !Paths.Equals(name, PreviewName))
                throw new IOException("A separate or development copy exists at " + path + ". Back it up outside your scan folders before continuing.");
            plan.Old = path;
            plan.Bundle = Directory.Exists(path);
            plan.Fingerprint = Inspect(path, plan.Bundle, out plan.Version);
            if (plan.Version == Preview)
            {
                plan.Action = "Back up & install";
                continue;
            }
            if (!Paths.Equals(name, Plugin) && plan.Version != "1.1")
                throw new IOException("Unexpected plug-in name. No changes were made.");
            Version installed = new Version(plan.Version);
            if (installed > Current) throw new IOException("A newer BLANDA is installed. Downgrades are blocked.");
            plan.Action = installed.Major == 1 ? "Back up & install" : installed == Current ? "Reinstall" : "Update";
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
        Directory.CreateDirectory(root);
        CheckPath(root);
        string dir = Path.Combine(root, plan.Version + " - " + DateTime.UtcNow.ToString("yyyyMMdd-HHmmss") +
            "-" + Guid.NewGuid().ToString("N").Substring(0, 8));
        Directory.CreateDirectory(dir);
        CheckPath(dir);
        return Path.Combine(dir, Path.GetFileName(plan.Old));
    }

    static void Move(string from, string to, bool bundle)
    {
        if (bundle) Directory.Move(from, to);
        else File.Move(from, to);
    }

    internal static string Apply(Plan plan, bool uninstall)
    {
        Recheck(plan);
        if (uninstall)
        {
            if (!plan.CanRemove) throw new IOException("This copy cannot be uninstalled by this installer.");
            File.Delete(plan.Target);
            return null;
        }
        string vst = Path.GetDirectoryName(plan.Target);
        Directory.CreateDirectory(vst);
        CheckPath(vst);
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
                return null;
            }

            string backup = ReserveBackup(plan);
            if (!plan.Bundle && Paths.Equals(plan.Old, plan.Target))
            {
                File.Copy(plan.Old, backup, false);
                if (Hash(backup) != plan.Fingerprint) throw new IOException("Backup verification failed.");
                Recheck(plan);
                File.Replace(stage, plan.Target, null);
            }
            else
            {
                // Relocate a legacy name or a complete bundle on the same volume.
                Move(plan.Old, backup, plan.Bundle);
                try
                {
                    string version;
                    if (Inspect(backup, plan.Bundle, out version) != plan.Fingerprint)
                        throw new IOException("Backup verification failed.");
                    if (Scan(plan.Common, plan.UserVst).Old != null)
                        throw new IOException("Another installation appeared. Please restart setup.");
                    File.Move(stage, plan.Target);
                }
                catch
                {
                    try { Move(backup, plan.Old, plan.Bundle); }
                    catch (Exception ex) { throw new IOException("Restore the previous copy from " + backup, ex); }
                    throw;
                }
            }
            staged = false;
            return backup;
        }
        finally
        {
            if (staged) File.Delete(stage);
        }
    }

    static void ShowNotices(Form owner)
    {
        using (var view = new Form { Text = "BLANDA " + Package.Number + "  |  Notices, privacy and licence",
            Size = new Size(740, 540), StartPosition = FormStartPosition.CenterParent, ShowIcon = false })
        {
            var body = new TextBox { Multiline = true, ReadOnly = true, ScrollBars = ScrollBars.Vertical,
                Dock = DockStyle.Fill, Font = owner.Font, Text = ReadText("notices") };
            var close = new Button { Dock = DockStyle.Bottom, Height = 42, Text = "Close", DialogResult = DialogResult.Cancel };
            view.Controls.Add(body);
            view.Controls.Add(close);
            view.CancelButton = close;
            view.Shown += delegate { body.Select(0, 0); };
            view.ShowDialog(owner);
        }
    }

    static Form CreatePrompt(Plan plan)
    {
        string target = plan.Target;
        bool legacy = plan.Version == "1.1";
        string action = plan.Old == null ? "Install one VST3 instrument for all users" :
            plan.Version == Preview ? "Replace the test build with BLANDA " + Package.Number + "?" :
            legacy ? "Replace BLANDA 1.1 with BLANDA " + Package.Number + "?" :
            plan.Action + " BLANDA " + plan.Version + (plan.Action == "Update" ? " to " + Package.Number : "") + "?";
        string detail = plan.Old == null ? "Check custom scan folders for other copies before installing." :
            "Setup will back up " + Path.GetFileName(plan.Old) + " outside the scan folder before replacing it. Presets stay in place. " +
            (legacy || plan.Version == Preview ? "Older projects may sound different. Save a copy or render important tracks first. " : "") +
            "\n\nBackup folder\n" + Path.Combine(plan.Common, Archive);
        Color gold = Color.FromArgb(255, 201, 133);
        var form = new Form { Text = Title, ShowIcon = false, MaximizeBox = false,
            FormBorderStyle = FormBorderStyle.FixedDialog, StartPosition = FormStartPosition.CenterScreen,
            BackColor = Color.FromArgb(32, 30, 27), ForeColor = Color.FromArgb(249, 242, 228),
            Font = new Font("Segoe UI", 10), AutoSize = true, AutoSizeMode = AutoSizeMode.GrowAndShrink };
        var stack = new FlowLayoutPanel { AutoSize = true, AutoSizeMode = AutoSizeMode.GrowAndShrink,
            FlowDirection = FlowDirection.TopDown, WrapContents = false, Padding = new Padding(24,16,24,16) };
        form.Controls.Add(stack);
        stack.Controls.Add(new Label { Text = "BLANDA  " + Package.Number, AutoSize = true,
            Font = new Font("Georgia", 23, FontStyle.Bold), ForeColor = gold });
        foreach (string line in new[] {
            action,
            target,
            "Close your audio host first. " + detail,
            "Requires the Visual C++ x64 Redistributable and Microsoft Edge WebView2 Runtime. Its SmartScreen feature collects and sends usage information to Microsoft. See Notices for details and privacy links.",
            "Copyright 2026 Wiseman. You may modify and share this software under GNU AGPL v3 only. No warranty to the extent allowed by law." })
        {
            stack.Controls.Add(new Label { AutoSize = true, MaximumSize = new Size(490, 0),
                Margin = new Padding(4, 10, 4, 0), Text = line, UseMnemonic = false,
                ForeColor = line == target ? gold : form.ForeColor });
        }
        var buttons = new FlowLayoutPanel { AutoSize = true, WrapContents = false, Margin = new Padding(0,20,0,0) };
        stack.Controls.Add(buttons);
        var info = new Button { Text = "Notices && licence", AutoSize = true, FlatStyle = FlatStyle.Flat };
        info.Click += delegate { ShowNotices(form); };
        var cancel = new Button { Text = "Cancel", DialogResult = DialogResult.Cancel, FlatStyle = FlatStyle.Flat };
        var remove = new Button { Text = "Uninstall...", DialogResult = DialogResult.No, FlatStyle = FlatStyle.Flat };
        var install = new Button { Text = plan.Action.Replace("&", "&&"), DialogResult = DialogResult.OK,
            FlatStyle = FlatStyle.Flat, BackColor = gold, ForeColor = form.BackColor };
        foreach (var b in plan.CanRemove ? new[] { info, remove, cancel, install } : new[] { info, cancel, install })
        {
            b.AutoSize = true;
            b.MinimumSize = new Size(96, 38);
            b.Padding = new Padding(8, 2, 8, 2);
            buttons.Controls.Add(b);
        }
        form.CancelButton = cancel;
        form.Shown += delegate { cancel.Focus(); };
        return form;
    }

    [STAThread]
    static int Main()
    {
        Application.EnableVisualStyles();
        for (;;)
        {
            try { return RunSetup(); }
            catch (Exception ex)
            {
                int code = ex.HResult & 0xffff;
                string message = ex is IOException && (code == 32 || code == 33)
                    ? "This plug-in is in use. Close your audio host, then choose Retry."
                    : ex.Message;
                if (MessageBox.Show(message + "\n\nRetry scans the folders again before asking for confirmation.",
                    Title, MessageBoxButtons.RetryCancel, MessageBoxIcon.Warning, MessageBoxDefaultButton.Button2)
                    != DialogResult.Retry) return 2;
            }
        }
    }

    static int RunSetup()
    {
        string common = Environment.GetFolderPath(Environment.SpecialFolder.CommonProgramFiles);
        string user = Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData);
        if (!Environment.Is64BitProcess || String.IsNullOrEmpty(common) || String.IsNullOrEmpty(user))
            throw new InvalidOperationException("Windows x64 and standard program folders are required.");
        string userVst = Path.Combine(user, "Programs", "Common", "VST3");
        Plan plan = Scan(common, userVst);
        DialogResult choice;
        using (var form = CreatePrompt(plan)) choice = form.ShowDialog();
        bool remove = choice == DialogResult.No && plan.CanRemove;
        if (choice != DialogResult.OK && !remove) return 1;
        if (remove && MessageBox.Show("Uninstall BLANDA " + plan.Version + " for all users?\n\n" +
            plan.Target + "\n\nOnly this file will be removed. Presets and backups will be kept. " +
            "Projects using BLANDA will need it installed again.", Title, MessageBoxButtons.YesNo,
            MessageBoxIcon.Warning, MessageBoxDefaultButton.Button2) != DialogResult.Yes) return 1;
        string backup = Apply(plan, remove);
        string message = remove ? "BLANDA " + plan.Version + " uninstalled. Presets and backups were kept." :
            "Installed BLANDA " + Package.Number + ".\n\n" + plan.Target +
            (backup == null ? "" : "\n\nPrevious version saved to:\n" + backup) +
            "\n\nRestart your host and rescan instruments. Run this installer again to uninstall.";
        MessageBox.Show(message, Title, MessageBoxButtons.OK, MessageBoxIcon.Information);
        return 0;
    }
}
