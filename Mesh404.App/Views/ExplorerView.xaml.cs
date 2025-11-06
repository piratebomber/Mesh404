using System;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Runtime.InteropServices;
using System.Windows;
using System.Windows.Controls;

namespace Mesh404.App.Views
{
    public partial class ExplorerView : UserControl
    {
        [DllImport("Mesh404.Core.dll", CallingConvention = CallingConvention.Cdecl)] private static extern int M404_GeneratePuzzleFiles();

        public string SandboxPath { get; set; } = string.Empty;

        public ExplorerView()
        {
            InitializeComponent();
            Loaded += (_, __) => { PathBox.Text = SandboxPath; RefreshList(); };
            RefreshBtn.Click += (_, __) => RefreshList();
            FilesList.SelectionChanged += (_, __) => LoadPreview();
            OpenBtn.Click += (_, __) =>
            {
                if (FilesList.SelectedItem is string p && File.Exists(p))
                {
                    try { Process.Start("notepad.exe", p); } catch {}
                }
            };
            GenCluesBtn.Click += (_, __) => { var n = M404_GeneratePuzzleFiles(); RefreshList(); };
            OpenFolderBtn.Click += (_, __) => { try { Process.Start("explorer.exe", SandboxPath); } catch {} };
        }

        private void RefreshList()
        {
            FilesList.Items.Clear();
            if (Directory.Exists(SandboxPath))
            {
                foreach (var f in Directory.GetFiles(SandboxPath).OrderByDescending(File.GetCreationTime))
                    FilesList.Items.Add(f);
            }
        }

        private void LoadPreview()
        {
            Preview.Clear();
            if (FilesList.SelectedItem is string p && File.Exists(p))
            {
                try { Preview.Text = File.ReadAllText(p); } catch {}
            }
        }
    }
}
