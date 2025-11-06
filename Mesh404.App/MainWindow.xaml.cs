using Microsoft.Web.WebView2.Wpf;
using Mesh404.App.Controls;
using Mesh404.App.Views;
using System;
using System.ComponentModel;
using System.Diagnostics;
using System.IO;
using System.Runtime.InteropServices;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Interop;
using System.Windows.Media;
using System.Windows.Threading;

namespace Mesh404.App
{
    public partial class MainWindow : Window
    {
        [DllImport("Mesh404.Core.dll", CallingConvention = CallingConvention.Cdecl)] private static extern bool M404_Init(IntPtr hwnd, int w, int h);
        [DllImport("Mesh404.Core.dll", CallingConvention = CallingConvention.Cdecl)] private static extern void M404_Resize(int w, int h);
        [DllImport("Mesh404.Core.dll", CallingConvention = CallingConvention.Cdecl)] private static extern void M404_Update(float dt);
        [DllImport("Mesh404.Core.dll", CallingConvention = CallingConvention.Cdecl)] private static extern void M404_Render();
        [DllImport("Mesh404.Core.dll", CallingConvention = CallingConvention.Cdecl)] private static extern void M404_Shutdown();
        [DllImport("Mesh404.Core.dll", CallingConvention = CallingConvention.Cdecl)] private static extern void M404_SetScene(uint scene);
        [DllImport("Mesh404.Core.dll", CallingConvention = CallingConvention.Cdecl)] private static extern void M404_StartCutscene(uint id);
        [DllImport("Mesh404.Core.dll", CallingConvention = CallingConvention.Cdecl)] private static extern void M404_StartRoomdeck();
        [DllImport("Mesh404.Core.dll", CallingConvention = CallingConvention.Cdecl)] private static extern void M404_SetInputState(int up,int down,int left,int right);
        [DllImport("Mesh404.Core.dll", CallingConvention = CallingConvention.Cdecl)] private static extern void M404_SetLook(float dx, float dy);
        [DllImport("Mesh404.Core.dll", CallingConvention = CallingConvention.Cdecl)] private static extern int M404_GetMazeStatus();
        [DllImport("Mesh404.Core.dll", CallingConvention = CallingConvention.Cdecl)] private static extern void M404_ResetMaze();
        [DllImport("Mesh404.Core.dll", CallingConvention = CallingConvention.Cdecl)] private static extern void M404_SetAction(int action);
        [DllImport("Mesh404.Core.dll", CallingConvention = CallingConvention.Cdecl)] private static extern int M404_GetCollectStatus();
        [DllImport("Mesh404.Core.dll", CallingConvention = CallingConvention.Cdecl)] private static extern void M404_ResetCollect();
        [DllImport("Mesh404.Core.dll", CallingConvention = CallingConvention.Cdecl)] private static extern int M404_GetRoomdeckStatus();
        [DllImport("Mesh404.Core.dll", CharSet = CharSet.Unicode, CallingConvention = CallingConvention.Cdecl)] private static extern void M404_SetSandboxRoot(string path);
        [DllImport("Mesh404.Core.dll", CallingConvention = CallingConvention.Cdecl)] private static extern int M404_GeneratePuzzleFiles();

        private readonly DispatcherTimer _timer = new() { Interval = TimeSpan.FromMilliseconds(16) };
        private DateTime _last = DateTime.Now;
        private string _sandbox = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "Mesh404");
        private SaveState _save = new();

        private AppWindow? _filesWin; private AppWindow? _webWin; private AppWindow? _miniWin; private AppWindow? _termWin;
        private WebView2? _webView;
        private AppWindow? _roomWin;
        private bool _roomLookCaptured=false; private Point _roomLast;

        public MainWindow()
        {
            InitializeComponent();
            Loaded += OnLoaded;
            SizeChanged += (_, __) => { if (RenderHost.IsInitialized) M404_Resize((int)RenderHost.ActualWidth, (int)RenderHost.ActualHeight); };

            // Splash then transition
            var splashTimer = new DispatcherTimer { Interval = TimeSpan.FromSeconds(2) };
            splashTimer.Tick += (_, __) =>
            {
                splashTimer.Stop();
                Splash.Visibility = Visibility.Collapsed;
                Desktop.Visibility = Visibility.Visible;
                M404_SetScene(1); // desktop bg
                InitWindows();
            };
            splashTimer.Start();

            SecretHotspot.Click += (_, __) => OpenRoomdeck();
        }

        private void InitWindows()
        {
            WindowsArea.Children.Clear();

            // Files window
            _filesWin = new AppWindow { Width = 480, Height = 360, Title = "Files" };
            var explorer = new ExplorerView { SandboxPath = _sandbox };
            _filesWin.AppContent = explorer;
            WindowsArea.Children.Add(_filesWin); Canvas.SetLeft(_filesWin, 60); Canvas.SetTop(_filesWin, 80);

            // Web window
            _webWin = new AppWindow { Width = 640, Height = 420, Title = "Internet" };
            _webView = new WebView2 { Source = new Uri(System.IO.Path.GetFullPath("Assets/Web/home.html"), UriKind.Absolute) };
            _webView.NavigationCompleted += (s, e) => { if (_webView.Source != null && _webView.Source.ToString().Contains("trigger")) ShowFakeAdware(); };
            _webWin.AppContent = _webView;
            WindowsArea.Children.Add(_webWin); Canvas.SetLeft(_webWin, 360); Canvas.SetTop(_webWin, 120);

            // Minigame window
            _miniWin = new AppWindow { Width = 300, Height = 180, Title = "Minigame" };
            var miniPanel = new StackPanel { Margin = new Thickness(10) };
            var startCube = new Button { Content = "Creepy Spikes" };
            startCube.Click += (_, __) => M404_SetScene(2);
            var startMaze = new Button { Content = "Maze" };
            startMaze.Click += (_, __) => { M404_ResetMaze(); M404_SetScene(3); };
            var startCollect = new Button { Content = "Collect Shards" };
            startCollect.Click += (_, __) => { M404_ResetCollect(); M404_SetScene(5); };
            var playCut = new Button { Content = "Cutscene" };
            playCut.Click += (_, __) => { M404_StartCutscene(0); };
            var stop = new Button { Content = "Stop" };
            stop.Click += (_, __) => M404_SetScene(1);
            miniPanel.Children.Add(startCube); miniPanel.Children.Add(startMaze); miniPanel.Children.Add(startCollect); miniPanel.Children.Add(playCut); miniPanel.Children.Add(stop);
            _miniWin.AppContent = miniPanel;
            WindowsArea.Children.Add(_miniWin); Canvas.SetLeft(_miniWin, 80); Canvas.SetTop(_miniWin, 480);

            // Terminal puzzle window
            _termWin = new AppWindow { Width = 500, Height = 220, Title = "Terminal" };
            var termBox = new TextBox { AcceptsReturn = true, FontFamily = new FontFamily("Consolas"), Background = new SolidColorBrush(Color.FromRgb(10,10,12)), Foreground = Brushes.LightGreen };
            termBox.Text = "> type 'mesh404 unlock' to proceed\n> ";
            termBox.KeyDown += (s, e) =>
            {
                if (e.Key == Key.Enter)
                {
                    var lines = termBox.Text.Split('\n');
                    var last = lines[^1].Trim();
                    if (last.EndsWith("mesh404 unlock", StringComparison.OrdinalIgnoreCase))
                    {
                        _save.TerminalSolved = true; SaveManager.Save(_save);
                        termBox.AppendText("\naccess granted\n> ");
                        ShowFakeAdware();
                    }
                    else termBox.AppendText("\n> ");
                    termBox.CaretIndex = termBox.Text.Length; termBox.ScrollToEnd();
                    e.Handled = true;
                }
            };
            _termWin.AppContent = termBox;
            WindowsArea.Children.Add(_termWin); Canvas.SetLeft(_termWin, 740); Canvas.SetTop(_termWin, 400);

            WindowsArea.Focusable = true;
            WindowsArea.KeyDown += OnKeyState;
            WindowsArea.KeyUp += OnKeyState;
            WindowsArea.Focus();
        }

        private void OpenRoomdeck()
        {
            if (_roomWin != null && WindowsArea.Children.Contains(_roomWin)) return;
            _roomWin = new AppWindow { Width = 520, Height = 220, Title = "roomdeck" };
            var panel = new StackPanel { Margin = new Thickness(10) };
            var tb = new TextBlock { Text = "roomdeck: click here to capture mouse; move to look; WASD/Arrows to move; ESC to release", Foreground = Brushes.LightGray };
            panel.Children.Add(tb);
            _roomWin.AppContent = panel;
            WindowsArea.Children.Add(_roomWin); Canvas.SetLeft(_roomWin, 600); Canvas.SetTop(_roomWin, 120);

            // Input capture for look
            _roomWin.MouseLeftButtonDown += (s, e) => { _roomLookCaptured = true; _roomLast = e.GetPosition(_roomWin); _roomWin.CaptureMouse(); };
            _roomWin.MouseMove += (s, e) => {
                if (_roomLookCaptured)
                {
                    var p = e.GetPosition(_roomWin);
                    var dx = p.X - _roomLast.X; var dy = p.Y - _roomLast.Y; _roomLast = p;
                    M404_SetLook((float)dx, (float)dy);
                }
            };
            _roomWin.KeyDown += (s, e) => { if (e.Key == Key.Escape && _roomLookCaptured) { _roomLookCaptured=false; _roomWin.ReleaseMouseCapture(); } };

            // Start scene and monitor for completion to restart
            M404_StartRoomdeck();
        }

        private void OnKeyState(object sender, KeyEventArgs e)
        {
            bool up = Keyboard.IsKeyDown(Key.W) || Keyboard.IsKeyDown(Key.Up);
            bool down = Keyboard.IsKeyDown(Key.S) || Keyboard.IsKeyDown(Key.Down);
            bool left = Keyboard.IsKeyDown(Key.A) || Keyboard.IsKeyDown(Key.Left);
            bool right = Keyboard.IsKeyDown(Key.D) || Keyboard.IsKeyDown(Key.Right);
            bool action = Keyboard.IsKeyDown(Key.Space) || Keyboard.IsKeyDown(Key.Enter);
            M404_SetInputState(up?1:0, down?1:0, left?1:0, right?1:0);
            M404_SetAction(action?1:0);
        }

        private void OnLoaded(object sender, RoutedEventArgs e)
        {
            _save = SaveManager.Load();
            Directory.CreateDirectory(_sandbox);
            M404_SetSandboxRoot(_sandbox);
            RenderHost.InitializeD3D = (hwnd, w, h) => M404_Init(hwnd, w, h);
            RenderHost.OnResizeD3D = (w, h) => M404_Resize(w, h);

            _last = DateTime.Now;
            _timer.Tick += (_, __) =>
            {
                var now = DateTime.Now;
                float dt = (float)(now - _last).TotalSeconds;
                _last = now;
                M404_Update(dt);
                M404_Render();
                // roomdeck completion -> restart
                if (M404_GetRoomdeckStatus() == 1)
                {
                    TryRestart();
                    return;
                }
                // poll game completion
                if (M404_GetMazeStatus() == 1 && !_save.MazeCompleted)
                {
                    _save.MazeCompleted = true; SaveManager.Save(_save);
                    M404_SetScene(1);
                    ShowFakeAdware();
                }
                if (M404_GetCollectStatus() == 1 && !_save.ShardsCollected)
                {
                    _save.ShardsCollected = true; SaveManager.Save(_save);
                    M404_SetScene(1);
                    ShowFakeAdware();
                }
            };
            _timer.Start();
        }

        protected override void OnClosing(CancelEventArgs e)
        {
            _timer.Stop();
            M404_Shutdown();
            base.OnClosing(e);
        }

        // Taskbar buttons open/bring to front
        private void OnFiles(object sender, RoutedEventArgs e) => BringWindow(_filesWin);
        private void OnInternet(object sender, RoutedEventArgs e) => BringWindow(_webWin);
        private void OnMiniGame(object sender, RoutedEventArgs e) => BringWindow(_miniWin);
        private void OnSettings(object sender, RoutedEventArgs e) => BringWindow(_termWin);

        private void BringWindow(AppWindow? w)
        {
            if (w == null) return;
            if (!WindowsArea.Children.Contains(w)) WindowsArea.Children.Add(w);
            int maxZ = WindowsArea.Children.Count - 1;
            Panel.SetZIndex(w, maxZ);
        }

        private void ShowFakeAdware()
        {
            var panel = new StackPanel { Orientation = Orientation.Vertical };
            for (int i = 0; i < 3; i++)
            {
                var tb = new TextBlock
                {
                    Text = "WARNING: MESH404 OPTIMIZER REQUIRED!",
                    Foreground = Brushes.Lime,
                    Background = new SolidColorBrush(Color.FromArgb(180, 0, 0, 0)),
                    Margin = new Thickness(10),
                    FontSize = 24
                };
                panel.Children.Add(tb);
            }
            AdwareLayer.Items.Add(panel);
        }

        private void TryRestart()
        {
            try
            {
                var asm = System.Reflection.Assembly.GetEntryAssembly()?.Location;
                if (!string.IsNullOrEmpty(asm))
                {
                    if (System.IO.Path.GetExtension(asm).Equals(".dll", StringComparison.OrdinalIgnoreCase))
                        Process.Start("dotnet", $"\"{asm}\"");
                    else
                        Process.Start(asm);
                }
            }
            catch {}
            finally { Application.Current.Shutdown(); }
        }
    }
}
