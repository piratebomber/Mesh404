using System;
using System.Runtime.InteropServices;
using System.Windows;
using System.Windows.Interop;

namespace Mesh404.App
{
    public class SwapChainHost : HwndHost
    {
        public Func<IntPtr, int, int, bool>? InitializeD3D;
        public Action<int, int>? OnResizeD3D;
        public bool IsInitialized { get; private set; }
        private IntPtr _hwnd;

        protected override HandleRef BuildWindowCore(HandleRef hwndParent)
        {
            var hInstance = Marshal.GetHINSTANCE(typeof(SwapChainHost).Module);
            _hwnd = NativeMethods.CreateWindowEx(0, "Static", "",
                0x40000000 /*WS_CHILD*/ | 0x10000000 /*WS_VISIBLE*/, 0, 0,
                (int)ActualWidth <= 0 ? 640 : (int)ActualWidth,
                (int)ActualHeight <= 0 ? 360 : (int)ActualHeight,
                hwndParent.Handle, IntPtr.Zero, hInstance, IntPtr.Zero);

            IsInitialized = InitializeD3D?.Invoke(_hwnd, (int)ActualWidth, (int)ActualHeight) ?? false;
            return new HandleRef(this, _hwnd);
        }

        protected override void DestroyWindowCore(HandleRef hwnd)
        {
            NativeMethods.DestroyWindow(hwnd.Handle);
        }

        protected override void OnRenderSizeChanged(SizeChangedInfo sizeInfo)
        {
            base.OnRenderSizeChanged(sizeInfo);
            if (IsInitialized)
            {
                OnResizeD3D?.Invoke((int)ActualWidth, (int)ActualHeight);
            }
        }

        private static class NativeMethods
        {
            [DllImport("user32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
            public static extern IntPtr CreateWindowEx(int exStyle, string className, string windowName, int style,
                int x, int y, int width, int height, IntPtr parent, IntPtr menu, IntPtr hInstance, IntPtr param);

            [DllImport("user32.dll")] public static extern bool DestroyWindow(IntPtr hwnd);
        }
    }
}
