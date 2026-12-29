// Copyright 2026 Wiseman. SPDX-License-Identifier: AGPL-3.0-only
// A first-install helper for the Windows x64 VST3 file.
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
[assembly: AssemblyVersion("2.0.0.0")]
[assembly: AssemblyInformationalVersion("2.0")]

internal static class BlandaSetup
{
    const string Title = "BLANDA 2.0  |  VST3 for Windows x64";
    const string Plugin = "BLANDA.vst3";

    static void CheckFolder(string folder)
    {
        if ((File.GetAttributes(folder) & FileAttributes.ReparsePoint) != 0)
            throw new IOException("The destination is a link. Use manual installation instead.");
    }

    static void CheckExisting(string folder)
    {
        if (!Directory.Exists(folder)) return;
        CheckFolder(folder);
        if (Directory.GetFileSystemEntries(folder, "BLANDA*.vst3").Length > 0)
            throw new IOException("A BLANDA plug-in already exists in " + folder +
                ".\n\nNo existing plug-in was changed. Back up your projects and check which version is installed before updating manually.");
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

    internal static void CopyPlugin(string common, string userVst)
    {
        if (!Directory.Exists(common)) throw new DirectoryNotFoundException("Common Files was not found.");
        CheckFolder(common);
        string vst = Path.Combine(common, "VST3");
        CheckExisting(userVst);
        CheckExisting(vst);
        Directory.CreateDirectory(vst);
        CheckFolder(vst);
        string target = Path.Combine(vst, Plugin);
        string stage = Path.Combine(vst, "." + Guid.NewGuid().ToString("N") + ".tmp");
        bool staged = false;
        try
        {
            using (Stream input = Resource("instrument"))
            using (var file = new FileStream(stage, FileMode.CreateNew, FileAccess.ReadWrite, FileShare.None))
            {
                staged = true;
                input.CopyTo(file);
                file.Flush(true);
                file.Position = 0;
                using (var hash = SHA256.Create())
                {
                    string digest = BitConverter.ToString(hash.ComputeHash(file)).Replace("-", "");
                    if (!String.Equals(digest, ReadText("digest").Trim(), StringComparison.OrdinalIgnoreCase))
                        throw new IOException("The plug-in failed its integrity check. Download a fresh copy.");
                }
            }
            CheckExisting(userVst);
            CheckExisting(vst);
            // Same-volume rename. If another installer won the race this move fails.
            File.Move(stage, target);
            staged = false;
        }
        finally
        {
            if (staged) File.Delete(stage);
        }
    }

    static void ShowNotices(Form owner)
    {
        using (var view = new Form { Text = "BLANDA 2.0  |  Notices, privacy and licence",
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

    static Form CreatePrompt(string target)
    {
        Color gold = Color.FromArgb(255, 201, 133);
        var form = new Form { Text = Title, ShowIcon = false, MaximizeBox = false,
            FormBorderStyle = FormBorderStyle.FixedDialog, StartPosition = FormStartPosition.CenterScreen,
            BackColor = Color.FromArgb(32, 30, 27), ForeColor = Color.FromArgb(249, 242, 228),
            Font = new Font("Segoe UI", 10), AutoSize = true, AutoSizeMode = AutoSizeMode.GrowAndShrink };
        var stack = new FlowLayoutPanel { AutoSize = true, AutoSizeMode = AutoSizeMode.GrowAndShrink,
            FlowDirection = FlowDirection.TopDown, WrapContents = false, Padding = new Padding(24,16,24,16) };
        form.Controls.Add(stack);
        stack.Controls.Add(new Label { Text = "BLANDA  2.0", AutoSize = true,
            Font = new Font("Georgia", 23, FontStyle.Bold), ForeColor = gold });
        foreach (string line in new[] {
            "Install one VST3 instrument for all users",
            target,
            "Close your audio host first. Setup stops if it finds an existing BLANDA in a standard VST3 folder. Check custom folders for older copies.",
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
        var install = new Button { Text = "Install", DialogResult = DialogResult.OK,
            FlatStyle = FlatStyle.Flat, BackColor = gold, ForeColor = form.BackColor };
        foreach (var b in new[] { info, cancel, install })
        {
            b.AutoSize = true;
            b.MinimumSize = new Size(110, 38);
            b.Padding = new Padding(8, 2, 8, 2);
            buttons.Controls.Add(b);
        }
        form.CancelButton = cancel;
        return form;
    }

    [STAThread]
    static int Main()
    {
        try
        {
            Application.EnableVisualStyles();
            string common = Environment.GetFolderPath(Environment.SpecialFolder.CommonProgramFiles);
            string user = Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData);
            if (!Environment.Is64BitProcess || String.IsNullOrEmpty(common) || String.IsNullOrEmpty(user))
                throw new InvalidOperationException("Windows x64 and standard program folders are required.");
            string userVst = Path.Combine(user, "Programs", "Common", "VST3");
            string target = Path.Combine(common, "VST3", Plugin);
            using (var form = CreatePrompt(target))
                if (form.ShowDialog() != DialogResult.OK) return 1;
            CopyPlugin(common, userVst);
            MessageBox.Show("Installed BLANDA 2.0.\n\n" + target +
                "\n\nStart your host and rescan instruments. To uninstall, close the host and remove only this file.",
                Title, MessageBoxButtons.OK, MessageBoxIcon.Information);
            return 0;
        }
        catch (Exception ex)
        {
            MessageBox.Show("Installation stopped.\n\n" + ex.Message, Title, MessageBoxButtons.OK, MessageBoxIcon.Warning);
            return 2;
        }
    }
}
