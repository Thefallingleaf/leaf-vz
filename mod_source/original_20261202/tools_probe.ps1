param([string]$Exe = 'D:\Program Files (x86)\Plants_Vs_Zombies_V1.0.0.1051_EN\Plants_Vs_Zombies_V1.0.0.1051_EN\PlantsVsZombies.exe',
      [int]$WaitMs = 9000,
      [string]$OutDir = "$env:TEMP\pvz_sens_build\shots")

Add-Type -AssemblyName System.Drawing
$sig = @'
using System;
using System.Runtime.InteropServices;
using System.Text;
public class W {
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
  [DllImport("user32.dll")] public static extern int GetWindowText(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll")] public static extern int GetClassName(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern bool GetCursorInfo(ref CURSORINFO ci);
  [DllImport("user32.dll")] public static extern IntPtr GetClassLongPtr(IntPtr h, int idx);
  [DllImport("user32.dll")] public static extern IntPtr GetCursor();
  [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr hdc, uint flags);
  [DllImport("user32.dll")] public static extern IntPtr GetDC(IntPtr h);
  [DllImport("user32.dll")] public static extern int ReleaseDC(IntPtr h, IntPtr dc);
  [DllImport("user32.dll")] public static extern bool SetCursorPos(int x, int y);
  [DllImport("user32.dll")] public static extern bool GetCursorPos(out POINT p);
  [DllImport("gdi32.dll")] public static extern bool BitBlt(IntPtr dst,int x,int y,int w,int h,IntPtr src,int sx,int sy,int rop);
  [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L,T,R,B; }
  [StructLayout(LayoutKind.Sequential)] public struct POINT { public int X,Y; }
  [StructLayout(LayoutKind.Sequential)] public struct CURSORINFO { public int cbSize; public int flags; public IntPtr hCursor; public POINT ptScreenPos; }
}
'@
Add-Type -TypeDefinition $sig

New-Item -ItemType Directory -Force -Path $OutDir | Out-Null

$p = Start-Process -FilePath $Exe -WorkingDirectory (Split-Path $Exe) -PassThru
"started pid=$($p.Id)"
Start-Sleep -Milliseconds $WaitMs
$p.Refresh()
if ($p.HasExited) { "PROCESS EXITED code=$($p.ExitCode)"; exit }

$h = $p.MainWindowHandle
"hwnd=0x{0:X} title='{1}'" -f [int64]$h, $p.MainWindowTitle
if ($h -eq [IntPtr]::Zero) {
  # enumerate
  "no main window handle; enumerating..."
  exit
}
$sb = New-Object Text.StringBuilder 256
[void][W]::GetClassName($h, $sb, 256); "class='$($sb.ToString())'"
$sb2 = New-Object Text.StringBuilder 256
[void][W]::GetWindowText($h, $sb2, 256); "title='$($sb2.ToString())'"
$r = New-Object W+RECT
[void][W]::GetClientRect($h, [ref]$r); "client rect: $($r.L),$($r.T) - $($r.R),$($r.B)  => $($r.R)x$($r.B)"
$wr = New-Object W+RECT
[void][W]::GetWindowRect($h, [ref]$wr); "window rect: $($wr.L),$($wr.T) - $($wr.R),$($wr.B)"

$ci = New-Object W+CURSORINFO
$ci.cbSize = [Runtime.InteropServices.Marshal]::SizeOf($ci)
$ok = [W]::GetCursorInfo([ref]$ci)
"GetCursorInfo ok=$ok flags=$($ci.flags) hCursor=$($ci.hCursor) pos=$($ci.ptScreenPos.X),$($ci.ptScreenPos.Y) (CURSOR_SHOWING=1)"
"current cursor handle = $([W]::GetCursor())"
"class cursor = $([W]::GetClassLongPtr($h, -12))"   # GCLP_HCURSOR = -12

# capture via PrintWindow
$w = $wr.R - $wr.L; $hh = $wr.B - $wr.T
$bmp = New-Object Drawing.Bitmap $w, $hh
$g = [Drawing.Graphics]::FromImage($bmp)
$hdc = $g.GetHdc()
$ok = [W]::PrintWindow($h, $hdc, 0)
$g.ReleaseHdc($hdc); $g.Dispose()
$pw = Join-Path $OutDir 'printwindow.png'
$bmp.Save($pw, [Drawing.Imaging.ImageFormat]::Png)
"PrintWindow result=$ok saved $pw"
$bmp.Dispose()

# capture via screen BitBlt of window rect
$bmp2 = New-Object Drawing.Bitmap $w, $hh
$g2 = [Drawing.Graphics]::FromImage($bmp2)
$hdc2 = $g2.GetHdc()
$src = [W]::GetDC([IntPtr]::Zero)
[void][W]::BitBlt($hdc2, 0, 0, $w, $hh, $src, $wr.L, $wr.T, 0x00CC0020)
[void][W]::ReleaseDC([IntPtr]::Zero, $src)
$g2.ReleaseHdc($hdc2); $g2.Dispose()
$sc = Join-Path $OutDir 'screen.png'
$bmp2.Save($sc, [Drawing.Imaging.ImageFormat]::Png)
"screen capture saved $sc"
$bmp2.Dispose()

"pid=$($p.Id)  (left running for inspection)"
