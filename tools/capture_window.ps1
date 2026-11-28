# Screenshot just the running game window on Windows (works while it is in the
# background, as long as it is not minimised). Counterpart of capture_window.sh.
# usage: powershell -File tools/capture_window.ps1 out.png [-Screen] [-Name <process>]
#   -Screen  copy the window's screen rectangle instead of PrintWindow (use if
#            PrintWindow returns a black frame for the GL window).
param([string]$Out = "frame.png", [switch]$Screen, [string]$Name = "drakengard2")
$ErrorActionPreference = "Stop"
Add-Type -AssemblyName System.Drawing
Add-Type @"
using System;
using System.Runtime.InteropServices;
public static class CapWin {
    [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L, T, R, B; }
    [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
    [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr hdc, uint flags);
    [DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
}
"@
[CapWin]::SetProcessDPIAware() | Out-Null   # otherwise GetWindowRect is scaled on HiDPI displays
# (A game started from its launcher has the launcher's process beside it, with no window.)
$proc = Get-Process $Name -ErrorAction SilentlyContinue |
    Where-Object { $_.MainWindowHandle -ne [IntPtr]::Zero } | Select-Object -First 1
if (-not $proc) { Write-Error "game window not found"; exit 1 }
$hwnd = $proc.MainWindowHandle
$rect = New-Object CapWin+RECT
[CapWin]::GetWindowRect($hwnd, [ref]$rect) | Out-Null
$w = $rect.R - $rect.L; $h = $rect.B - $rect.T
if ($w -le 0 -or $h -le 0) { Write-Error "window has no size (minimised?)"; exit 1 }
$bmp = New-Object System.Drawing.Bitmap $w, $h
$g = [System.Drawing.Graphics]::FromImage($bmp)
if ($Screen) {
    $g.CopyFromScreen($rect.L, $rect.T, 0, 0, $bmp.Size)
} else {
    $hdc = $g.GetHdc()
    [CapWin]::PrintWindow($hwnd, $hdc, 2) | Out-Null   # 2 = PW_RENDERFULLCONTENT
    $g.ReleaseHdc($hdc)
}
$g.Dispose()
$path = [System.IO.Path]::GetFullPath((Join-Path (Get-Location) $Out))
$bmp.Save($path, [System.Drawing.Imaging.ImageFormat]::Png)
$bmp.Dispose()
Write-Output $path
