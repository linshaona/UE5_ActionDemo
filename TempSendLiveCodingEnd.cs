using System;
using System.Runtime.InteropServices;

internal static class TempSendLiveCodingEnd
{
	[DllImport("user32.dll")]
	private static extern bool EnumWindows(EnumWindowsProc lpEnumFunc, IntPtr lParam);

	private delegate bool EnumWindowsProc(IntPtr hWnd, IntPtr lParam);

	[DllImport("user32.dll")]
	private static extern bool IsWindowVisible(IntPtr hWnd);

	[DllImport("user32.dll", CharSet = CharSet.Unicode)]
	private static extern int GetWindowText(IntPtr hWnd, System.Text.StringBuilder text, int count);

	[DllImport("user32.dll", CharSet = CharSet.Unicode)]
	private static extern int GetClassName(IntPtr hWnd, System.Text.StringBuilder text, int count);

	[DllImport("user32.dll", CharSet = CharSet.Unicode)]
	private static extern IntPtr FindWindow(string lpClassName, string lpWindowName);

	[DllImport("user32.dll")]
	private static extern bool SetForegroundWindow(IntPtr hWnd);

	[DllImport("user32.dll")]
	private static extern bool ShowWindow(IntPtr hWnd, int nCmdShow);

	[DllImport("user32.dll")]
	private static extern void keybd_event(byte bVk, byte bScan, uint dwFlags, UIntPtr dwExtraInfo);

	private static void Main()
	{
		const uint KeyUp = 0x0002;
		const byte VkControl = 0x11;
		const byte VkAlt = 0x12;
		const byte VkF11 = 0x7A;

		IntPtr window = FindWindow("UnrealWindow", "ActionDemo - Unreal Editor");
		if (window == IntPtr.Zero)
		{
			Console.Error.WriteLine("Unreal Editor window not found");
			Environment.Exit(2);
		}

		ShowWindow(window, 9);
		if (!SetForegroundWindow(window))
		{
			Console.Error.WriteLine("Failed to focus Unreal Editor");
			Environment.Exit(3);
		}

		keybd_event(VkControl, 0, 0, UIntPtr.Zero);
		keybd_event(VkAlt, 0, 0, UIntPtr.Zero);
		keybd_event(VkF11, 0, 0, UIntPtr.Zero);
		keybd_event(VkF11, 0, KeyUp, UIntPtr.Zero);
		keybd_event(VkAlt, 0, KeyUp, UIntPtr.Zero);
		keybd_event(VkControl, 0, KeyUp, UIntPtr.Zero);
	}
}
