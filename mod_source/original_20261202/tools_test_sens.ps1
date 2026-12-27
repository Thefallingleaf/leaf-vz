param(
  [int]$Sens = 100,
  [string]$Helper = "$env:TEMP\pvz_sens_build\src\pvsens.exe"
)
Add-Type -AssemblyName System.Drawing
$sig = @'
using System;
using System.Runtime.InteropServices;
public class M3 {
  [DllImport("user32.dll")] public static extern bool SetCursorPos(int x, int y);
  [DllImport("user32.dll")] public static extern bool GetCursorPos(out POINT p);
  [DllImport("user32.dll")] public static extern void mouse_event(uint f, int dx, int dy, uint d, UIntPtr e);
  [DllImport("user32.dll")] public static extern IntPtr FindWindow(string c, string t);
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
  [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
  [StructLayout(LayoutKind.Sequential)] public struct POINT { public int X, Y; }
}
'@
Add-Type -TypeDefinition $sig

$dir = Split-Path $Helper
$ini = Join-Path $dir 'PvZ_MouseSensitivity.ini'
Set-Content -LiteralPath $ini -Encoding ASCII -Value @"
[Settings]
Sensitivity=$Sens
Enabled=1
AutoLaunch=0
Debug=2
[Keys]
Open=F7
Down=F6
Up=F8
"@
$log = [IO.Path]::ChangeExtension($ini, '.log')
Remove-Item $log -ErrorAction SilentlyContinue

Get-Process pvsens -ErrorAction SilentlyContinue | Stop-Process -Force -ErrorAction SilentlyContinue
Start-Sleep -Milliseconds 250
$h = Start-Process -FilePath $Helper -WorkingDirectory $dir -PassThru
Start-Sleep -Milliseconds 1600

$game = Get-Process PlantsVsZombies -ErrorAction SilentlyContinue | Select-Object -First 1
if (-not $game) { "NO GAME"; exit 1 }
[void][M3]::SetForegroundWindow($game.MainWindowHandle)
Start-Sleep -Milliseconds 400

$fg = [M3]::GetForegroundWindow()
$pid_ = 0
[void][M3]::GetWindowThreadProcessId($fg, [ref]$pid_)
"foreground pid=$pid_ game pid=$($game.Id)  (must match)"

# park at a known point, then inject two identical relative moves
[void][M3]::SetCursorPos(300, 520)
Start-Sleep -Milliseconds 300
$p0 = New-Object M3+POINT
[void][M3]::GetCursorPos([ref]$p0)

[M3]::mouse_event(0x0001, 40, 0, 0, [UIntPtr]::Zero)
Start-Sleep -Milliseconds 90
[M3]::mouse_event(0x0001, 40, 0, 0, [UIntPtr]::Zero)
Start-Sleep -Milliseconds 300

$p1 = New-Object M3+POINT
[void][M3]::GetCursorPos([ref]$p1)
$dx = $p1.X - $p0.X
$dy = $p1.Y - $p0.Y
"RESULT sens=$Sens start=($($p0.X),$($p0.Y)) end=($($p1.X),$($p1.Y)) dx=$dx dy=$dy"

Start-Sleep -Milliseconds 200
Get-Process pvsens -ErrorAction SilentlyContinue | Stop-Process -Force -ErrorAction SilentlyContinue
if (Test-Path $log) {
  $lines = Get-Content $log | Select-String -Pattern 'evt |hook|start'
  "--- log ($($lines.Count) lines) ---"
  $lines | Select-Object -First 12 | ForEach-Object { $_.Line }
}
