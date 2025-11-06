using System;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Controls.Primitives;
using System.Windows.Input;
using System.Windows.Media;

namespace Mesh404.App.Controls
{
    public partial class AppWindow : UserControl
    {
        public string Title { get => TitleText.Text; set => TitleText.Text = value; }
        public UIElement? AppContent { get => ContentHost.Content as UIElement; set => ContentHost.Content = value; }
        private Point _dragStart; private bool _dragging;
        private double _startW, _startH;

        public AppWindow()
        {
            InitializeComponent();
            TitleBar.MouseLeftButtonDown += (s, e) => { _dragStart = e.GetPosition(null); _dragging = true; CaptureMouse(); e.Handled = true; };
            TitleBar.MouseMove += (s, e) =>
            {
                if (_dragging)
                {
                    var p = e.GetPosition(null);
                    var dx = p.X - _dragStart.X; var dy = p.Y - _dragStart.Y;
                    Canvas.SetLeft(this, Canvas.GetLeft(this) + dx);
                    Canvas.SetTop(this, Canvas.GetTop(this) + dy);
                    _dragStart = p;
                }
            };
            TitleBar.MouseLeftButtonUp += (s, e) => { _dragging = false; ReleaseMouseCapture(); };
            CloseBtn.Click += (s, e) => { var parent = this.Parent as Panel; parent?.Children.Remove(this); };

            ResizeBR.DragStarted += (s, e) => { _startW = ActualWidth; _startH = ActualHeight; };
            ResizeBR.DragDelta += (s, e) => { Width = Math.Max(200, _startW + e.HorizontalChange); Height = Math.Max(120, _startH + e.VerticalChange); };
        }
    }
}
