param(
  [string]$Helper = "$env:TEMP\pvz_sens_build\src\pvsens.exe",
  [string]$ShotDir = "$env:TEMP\pvz_sens_build\shots"
)
Add-Type -AssemblyName System.Drawing
Add-Type -AssemblyName System.Windows.Forms
$sig = @'
using System;
using System.Runtime.InteropServices;
public class I9 {
  [DllImport("user32.dll")] public static extern bool SetCursorPos(int x, int y);
  [DllImport("user32.dll")] public static extern bool GetCursorPos(out POINT p);
  [DllImport("user32.dll")] public static extern void mouse_event(uint f, int dx, int dy, uint d, UIntPtr e);
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr h, int c);
  [DllImport("user32.dll")] public static extern bool IsIconic(IntPtr h);
  [DllImport("user32.dll")] public static extern void keybd_event(byte vk, byte scan, uint flags, UIntPtr extra);
  [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern bool ClientToScreen(IntPtr h, ref POINT p);
  [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
  [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
  [StructLayout(LayoutKind.Sequential)] public struct POINT { public int X, Y; }
  [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L, T, R, B; }
}
'@
Add-Type -TypeDefinition $sig

function Shot([string]$name) {
  $b = [Windows.Forms.Screen]::PrimaryScreen.Bounds
  $bmp = New-Object Drawing.Bitmap $b.Width, $b.Height
  $g = [Drawing.Graphics]::FromImage($bmp)
  $g.CopyFromScreen($b.X, $b.Y, 0, 0, $bmp.Size)
  $g.Dispose()
  $p = Join-Path $ShotDir $name
  $bmp.Save($p, [Drawing.Imaging.ImageFormat]::Png)
  $bmp.Dispose()
  "saved $p"
}
function Key([byte]$vk) {
  [I9]::keybd_event($vk, 0, 0, [UIntPtr]::Zero); Start-Sleep -Milliseconds 60
  [I9]::keybd_event($vk, 0, 2, [UIntPtr]::Zero); Start-Sleep -Milliseconds 250
}

$dir = Split-Path $Helper
$ini = Join-Path $dir 'PvZ_MouseSensitivity.ini'
$game = Get-Process PlantsVsZombies -ErrorAction SilentlyContinue | Select-Object -First 1
if (-not $game) { 'NO GAME'; exit 1 }
$gw = $game.MainWindowHandle
if ([I9]::IsIconic($gw)) { [void][I9]::ShowWindow($gw, 9); Start-Sleep -Milliseconds 800 }
[void][I9]::SetForegroundWindow($gw); Start-Sleep -Milliseconds 500

Set-Content -LiteralPath $ini -Encoding ASCII -Value @"
[Settings]
Sensitivity=100
Enabled=1
AutoLaunch=0
Debug=1
[Keys]
Open=F7
Down=F6
Up=F8
"@
Get-Process pvsens -ErrorAction SilentlyContinue | Stop-Process -Force -ErrorAction SilentlyContinue
Start-Sleep -Milliseconds 400
$h = Start-Process -FilePath $Helper -WorkingDirectory $dir -PassThru
Start-Sleep -Milliseconds 1500
[void][I9]::SetForegroundWindow($gw); Start-Sleep -Milliseconds 400

"--- open panel (F7) ---"
Key 0x76
Start-Sleep -Milliseconds 500
Shot 'ui1_open.png'

$r = New-Object I9+RECT
[void][I9]::GetClientRect($gw, [ref]$r)
$tl = New-Object I9+POINT
[void][I9]::ClientToScreen($gw, [ref]$tl)
"game client $($r.R)x$($r.B) at $($tl.X),$($tl.Y)"
"foreground visible=$([I9]::IsWindowVisible([I9]::GetForegroundWindow())) iconic=$([I9]::IsIconic($gw))"

# drag the knob: press somewhere on the right half of the track
$panelW = [int](540 * 1.25 * 0.71)
$panelH = [int](196 * 1.25 * 0.71)
$px = $tl.X + [int](($r.R - $panelW) / 2)
$py = $tl.Y + [int](56 * 1.25 * 0.71)
"panel at $px,$py size ${panelW}x${panelH}"
$trackY = $py + [int](104 * 1.25 * 0.71)
$trackX0 = $px + [int]((34 + 8) * 1.25 * 0.71)
$trackX1 = $px + $panelW - [int]((34 + 8) * 1.25 * 0.71)
"track $trackX0..$trackX1 at y=$trackY"

$targetX = $trackX0 + [int](($trackX1 - $trackX0) * 0.75)
[void][I9]::SetCursorPos($targetX, $trackY)
Start-Sleep -Milliseconds 250
[I9]::mouse_event(0x0002, 0, 0, 0, [UIntPtr]::Zero)   # left down
Start-Sleep -Milliseconds 200
[I9]::mouse_event(0x0004, 0, 0, 0, [UIntPtr]::Zero)   # left up
Start-Sleep -Milliseconds 600
Shot 'ui2_dragged.png'

"--- ini after drag ---"
$iniTxt = Get-Content $ini -Raw
($iniTxt -split "`n" | Select-String 'Sensitivity').Line
"--- log ---"
Get-Content ([IO.Path]::ChangeExtension($ini,'.log')) -Raw
