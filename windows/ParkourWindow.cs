using System;
using System.Drawing;
using System.Globalization;
using System.IO;
using System.Runtime.InteropServices;
using System.Windows.Forms;
using Microsoft.Web.WebView2.Core;
using Microsoft.Web.WebView2.WinForms;

internal sealed class ParkourWindow : Form
{
    private const string GameUrl = "https://rooftop-parkour.local/index.html";
    private const string GameTitle = "Rooftop Parkour R30";
    private readonly WebView2 game = new WebView2 { Dock = DockStyle.Fill };
    private readonly System.Windows.Forms.Timer inputTimer = new System.Windows.Forms.Timer { Interval = 12 };
    private readonly IntPtr inputBuffer = Marshal.AllocHGlobal(48);
    private bool captured;
    private double movementX, movementY;
    private Point? lastAbsolute;

    [STAThread]
    private static void Main()
    {
        Native.SetProcessDpiAwarenessContext(new IntPtr(-4));
        Application.EnableVisualStyles();
        Application.SetCompatibleTextRenderingDefault(false);
        Application.Run(new ParkourWindow());
    }

    private ParkourWindow()
    {
        Text = GameTitle;
        Icon = Icon.ExtractAssociatedIcon(Application.ExecutablePath);
        StartPosition = FormStartPosition.CenterScreen;
        ClientSize = new Size(1160, 690);
        MinimumSize = new Size(730, 480);
        BackColor = Color.FromArgb(18, 24, 33);
        Controls.Add(game);
        inputTimer.Tick += UpdateInput;
        Deactivate += (sender, args) => ReleaseCursor();
        ClientSizeChanged += (sender, args) => ReleaseCursor();
        Move += (sender, args) => ReleaseCursor();
        FormClosing += (sender, args) => ReleaseCursor();
        Shown += InitializeGame;
    }

    private async void InitializeGame(object sender, EventArgs args)
    {
        try
        {
            string data = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
                "RooftopParkour", "WindowsData");
            CoreWebView2Environment environment = await CoreWebView2Environment.CreateAsync(null, data);
            await game.EnsureCoreWebView2Async(environment);
            CoreWebView2 web = game.CoreWebView2;
            web.Settings.AreDefaultContextMenusEnabled = false;
            web.Settings.AreDevToolsEnabled = false;
            web.Settings.AreBrowserAcceleratorKeysEnabled = false;
            web.Settings.IsStatusBarEnabled = false;
            web.Settings.IsZoomControlEnabled = false;
            web.SetVirtualHostNameToFolderMapping("rooftop-parkour.local",
                Path.Combine(AppDomain.CurrentDomain.BaseDirectory, "game"), CoreWebView2HostResourceAccessKind.Deny);
            web.NavigationStarting += (s, e) => { e.Cancel = e.Uri != GameUrl; };
            web.NewWindowRequested += (s, e) => { e.Handled = true; };
            web.ProcessFailed += (s, e) => ReleaseCursor();
            web.WebMessageReceived += HandleGameMessage;
            web.Navigate(GameUrl);
        }
        catch (Exception error)
        {
            MessageBox.Show(this, "게임을 열 수 없습니다. WebView2 Runtime 설치를 확인해 주세요.\n\n" + error.Message,
                GameTitle, MessageBoxButtons.OK, MessageBoxIcon.Error);
            Close();
        }
    }

    private void HandleGameMessage(object sender, CoreWebView2WebMessageReceivedEventArgs args)
    {
        if (args.Source != GameUrl) return;
        string message;
        try { message = args.TryGetWebMessageAsString(); }
        catch (ArgumentException) { return; }
        if (message == "capture") CaptureCursor();
        if (message == "release") ReleaseCursor(true);
    }

    private void CaptureCursor()
    {
        if (captured) return;
        if (Native.GetForegroundWindow() != Handle || Native.AltDown())
        {
            SendStatus("released");
            return;
        }

        Point center = game.PointToScreen(new Point(game.ClientSize.Width / 2, game.ClientSize.Height / 2));
        Native.Rect bounds = new Native.Rect { Left = center.X, Top = center.Y, Right = center.X + 1, Bottom = center.Y + 1 };
        if (!Native.RegisterMouse(Handle) || !Native.ClipCursor(ref bounds))
        {
            Native.RegisterMouse(IntPtr.Zero);
            SendStatus("released");
            return;
        }

        captured = true;
        inputTimer.Start();
        Text = GameTitle + " · 커서 고정";
        SendStatus("locked");
    }

    private void ReleaseCursor(bool notify = false)
    {
        if (captured)
        {
            captured = false;
            Native.ClipCursor(IntPtr.Zero);
            Native.RegisterMouse(IntPtr.Zero);
            inputTimer.Stop();
            movementX = movementY = 0;
            lastAbsolute = null;
            Text = GameTitle;
            notify = true;
        }
        if (notify) SendStatus("released");
    }

    private void SendStatus(string message)
    {
        if (game.CoreWebView2 != null) game.CoreWebView2.PostWebMessageAsString(message);
    }

    private void UpdateInput(object sender, EventArgs args)
    {
        if (!captured) return;
        if (Native.GetForegroundWindow() != Handle || Native.AltDown())
        {
            ReleaseCursor();
            return;
        }
        if (movementX == 0 && movementY == 0) return;
        SendStatus(String.Format(CultureInfo.InvariantCulture, "move {0:0.##} {1:0.##}", movementX, movementY));
        movementX = movementY = 0;
    }

    protected override void WndProc(ref Message message)
    {
        if (captured && message.Msg == 0x00FF) ReadMovement(message.LParam);
        base.WndProc(ref message);
    }

    private void ReadMovement(IntPtr handle)
    {
        const int headerSize = 24;
        uint bytes = 48;
        if (Native.GetRawInputData(handle, 0x10000003, inputBuffer, ref bytes, headerSize) != 48 ||
            Marshal.ReadInt32(inputBuffer, 0) != 0) return;

        int flags = Marshal.ReadInt16(inputBuffer, headerSize);
        int x = Marshal.ReadInt32(inputBuffer, headerSize + 12);
        int y = Marshal.ReadInt32(inputBuffer, headerSize + 16);
        if ((flags & 1) == 0)
        {
            movementX += x;
            movementY += y;
            lastAbsolute = null;
        }
        else
        {
            Rectangle screen = (flags & 2) != 0 ? SystemInformation.VirtualScreen : Screen.PrimaryScreen.Bounds;
            Point absolute = new Point(screen.Left + (int)(x * (screen.Width - 1) / 65535.0),
                screen.Top + (int)(y * (screen.Height - 1) / 65535.0));
            if (lastAbsolute.HasValue)
            {
                movementX += absolute.X - lastAbsolute.Value.X;
                movementY += absolute.Y - lastAbsolute.Value.Y;
            }
            lastAbsolute = absolute;
        }
    }

    protected override void Dispose(bool disposing)
    {
        if (disposing)
        {
            ReleaseCursor();
            inputTimer.Dispose();
            Marshal.FreeHGlobal(inputBuffer);
        }
        base.Dispose(disposing);
    }

    private static class Native
    {
        [StructLayout(LayoutKind.Sequential)]
        internal struct Rect { public int Left, Top, Right, Bottom; }

        [StructLayout(LayoutKind.Sequential)]
        private struct RawDevice
        {
            public ushort UsagePage, Usage;
            public uint Flags;
            public IntPtr Target;
        }

        [DllImport("user32.dll")] internal static extern bool SetProcessDpiAwarenessContext(IntPtr context);
        [DllImport("user32.dll")] internal static extern IntPtr GetForegroundWindow();
        [DllImport("user32.dll")] private static extern short GetAsyncKeyState(int key);
        [DllImport("user32.dll")] internal static extern bool ClipCursor(ref Rect bounds);
        [DllImport("user32.dll")] internal static extern bool ClipCursor(IntPtr bounds);
        [DllImport("user32.dll")]
        internal static extern uint GetRawInputData(IntPtr input, uint command, IntPtr data, ref uint size, uint headerSize);
        [DllImport("user32.dll")]
        private static extern bool RegisterRawInputDevices(ref RawDevice device, uint count, uint size);

        internal static bool AltDown() { return (GetAsyncKeyState(0x12) & 0x8000) != 0; }

        internal static bool RegisterMouse(IntPtr target)
        {
            RawDevice device = new RawDevice
            {
                UsagePage = 1, Usage = 2, Flags = target == IntPtr.Zero ? 1u : 0x100u, Target = target
            };
            return RegisterRawInputDevices(ref device, 1, (uint)Marshal.SizeOf(typeof(RawDevice)));
        }
    }
}
