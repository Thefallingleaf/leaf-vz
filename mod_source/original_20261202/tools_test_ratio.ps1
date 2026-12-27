param([string]$Helper = "$env:TEMP\pvz_sens_build\src\pvsens.exe")
Add-Type -AssemblyName System.Drawing
$sig = @'
using System;
using System.Runtime.InteropServices;
public class M8 {
  [DllImport("user32.dll")] public static extern bool SetCursorPos(int x, int y);
  [DllImport("user32.dll")] public static extern bool GetCursorPos(out POINT p);
  [DllImport("user32.dll")] public static extern void mouse_event(uint f, int dx, int dy, uint d, UIntPtr e);
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr h, int c);
  [DllImport("user32.dll")] public static extern bool IsIconic(IntPtr h);
  [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern bool ClientToScreen(IntPtr h, ref POINT p);
  [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
  [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
  [StructLayout(LayoutKind.Sequential)] public struct POINT { public int X, Y; }
  [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L, T, R, B; }
}
'@
Add-Type -TypeDefinition $sig

$dir = Split-Path $Helper
$ini = Join-Path $dir 'PvZ_MouseSensitivity.ini'
$game = Get-Process PlantsVsZombies -ErrorAction SilentlyContinue | Select-Object -First 1
if (-not $game) { "NO GAME"; exit 1 }
$gw = $game.MainWindowHandle

function FocusGame {
  if ([M8]::IsIconic($gw)) { [void][M8]::ShowWindow($gw, 9); Start-Sleep -Milliseconds 700 }
  [void][M8]::SetForegroundWindow($gw)
  Start-Sleep -Milliseconds 450
}

FocusGame
$c = New-Object M8+RECT
[void][M8]::GetClientRect($gw, [ref]$c)
$tl = New-Object M8+POINT
[void][M8]::ClientToScreen($gw, [ref]$tl)
$cw = $c.R - $c.L; $ch = $c.B - $c.T
"game client ${cw}x${ch} at $($tl.X),$($tl.Y)"
$startX = $tl.X + [int]($cw * 0.35)
$startY = $tl.Y + [int]($ch * 0.5)
"test start point: $startX,$startY"

function Measure-Trial([int]$n) {
  $res = @()
  for ($i = 0; $i -lt $n; $i++) {
    FocusGame
    [void][M8]::SetCursorPos($startX, $startY)
    Start-Sleep -Milliseconds 300
    $p0 = New-Object M8+POINT
    [void][M8]::GetCursorPos([ref]$p0)
    [M8]::mouse_event(0x0001, 40, 0, 0, [UIntPtr]::Zero)
    Start-Sleep -Milliseconds 300
    $p1 = New-Object M8+POINT
    [void][M8]::GetCursorPos([ref]$p1)
    $res += ($p1.X - $p0.X)
    Start-Sleep -Milliseconds 120
  }
  return $res
}

function Run-Config([string]$label, [int]$sens) {
  Get-Process pvsens -ErrorAction SilentlyContinue | Stop-Process -Force -ErrorAction SilentlyContinue
  Start-Sleep -Milliseconds 400
  FocusGame
  if ($sens -ge 0) {
    Set-Content -LiteralPath $ini -Encoding ASCII -Value @"
[Settings]
Sensitivity=$sens
Enabled=1
AutoLaunch=0
Debug=0
[Keys]
Open=F7
Down=F6
Up=F8
"@
    $h = Start-Process -FilePath $Helper -WorkingDirectory $dir -PassThru
    Start-Sleep -Milliseconds 1500
    FocusGame
  }
  $d = Measure-Trial 4
  Get-Process pvsens -ErrorAction SilentlyContinue | Stop-Process -Force -ErrorAction SilentlyContinue
  Start-Sleep -Milliseconds 250
  "{0,-22} sens={1,-4} deltas=[{2}]  mean={3}" -f $label, $sens, ($d -join ','), [math]::Round(($d | Measure-Object -Average).Average,1)
}

Run-Config 'baseline (no helper)' -1
Run-Config 'helper 1.00x' 100
Run-Config 'helper 2.00x' 200
Run-Config 'helper 0.50x' 50
