param([string]$OutDir = "$env:TEMP\pvz_sens_build\shots")
Add-Type -AssemblyName System.Drawing
$sig = @'
using System;
using System.Text;
using System.Runtime.InteropServices;
public class W2 {
  public delegate bool EnumProc(IntPtr h, IntPtr p);
  [DllImport("user32.dll")] public static extern bool EnumWindows(EnumProc cb, IntPtr p);
  [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
  [DllImport("user32.dll")] public static extern int GetClassName(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern long GetWindowLongPtr(IntPtr h, int i);
  [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr dc, uint f);
  [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr h, int c);
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
  [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L,T,R,B; }
}
'@
Add-Type -TypeDefinition $sig

$procs = @{}
Get-Process pvsens,PlantsVsZombies -ErrorAction SilentlyContinue | ForEach-Object { $procs[[uint32]$_.Id] = $_.ProcessName }

$found = New-Object System.Collections.ArrayList
$cb = [W2+EnumProc]{
  param($h, $p)
  $pid_ = 0
  [void][W2]::GetWindowThreadProcessId($h, [ref]$pid_)
  if ($procs.ContainsKey([uint32]$pid_)) {
    $sb = New-Object Text.StringBuilder 128
    [void][W2]::GetClassName($h, $sb, 128)
    $r = New-Object W2+RECT
    [void][W2]::GetWindowRect($h, [ref]$r)
    $ex = [W2]::GetWindowLongPtr($h, -20)
    [void]$found.Add([pscustomobject]@{
      Proc = $procs[[uint32]$pid_]; Class = $sb.ToString(); Hwnd = $h
      Visible = [W2]::IsWindowVisible($h)
      Rect = "$($r.L),$($r.T)-$($r.R),$($r.B)"
      ExStyle = ('0x{0:X}' -f $ex)
    })
  }
  return $true
}
[void][W2]::EnumWindows($cb, [IntPtr]::Zero)
$found | Sort-Object Proc,Class | Format-Table -AutoSize

# grab the panel window content
$panel = $found | Where-Object { $_.Class -eq 'PvZSensPanelWnd' } | Select-Object -First 1
if ($panel) {
  $r = New-Object W2+RECT
  [void][W2]::GetWindowRect($panel.Hwnd, [ref]$r)
  $w = $r.R - $r.L; $h = $r.B - $r.T
  "panel hwnd=$($panel.Hwnd) size=${w}x${h} visible=$($panel.Visible)"
  $bmp = New-Object Drawing.Bitmap $w, $h
  $g = [Drawing.Graphics]::FromImage($bmp)
  $g.Clear([Drawing.Color]::Magenta)
  $dc = $g.GetHdc()
  $ok = [W2]::PrintWindow($panel.Hwnd, $dc, 2)   # PW_RENDERFULLCONTENT
  $g.ReleaseHdc($dc); $g.Dispose()
  $p = Join-Path $OutDir 'panel_printwindow.png'
  $bmp.Save($p, [Drawing.Imaging.ImageFormat]::Png)
  $bmp.Dispose()
  "PrintWindow ok=$ok -> $p"
} else { "panel window not found" }
