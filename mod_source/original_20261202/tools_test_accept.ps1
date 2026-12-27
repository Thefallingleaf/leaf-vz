param([string]$Inner = 'D:\Program Files (x86)\Plants_Vs_Zombies_V1.0.0.1051_EN\Plants_Vs_Zombies_V1.0.0.1051_EN')
Add-Type -AssemblyName System.Drawing
Add-Type -AssemblyName System.Windows.Forms
$sig = @'
using System; using System.Runtime.InteropServices;
public class AC {
  [DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
  [DllImport("user32.dll")] public static extern bool SetCursorPos(int x, int y);
  [DllImport("user32.dll")] public static extern bool GetCursorPos(out POINT p);
  [DllImport("user32.dll")] public static extern void mouse_event(uint f, int dx, int dy, uint d, UIntPtr e);
  [DllImport("user32.dll")] public static extern void keybd_event(byte vk, byte scan, uint flags, UIntPtr extra);
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr h, int c);
  [DllImport("user32.dll")] public static extern bool IsIconic(IntPtr h);
  [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern bool ClientToScreen(IntPtr h, ref POINT p);
  [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
  [StructLayout(LayoutKind.Sequential)] public struct POINT { public int X, Y; }
  [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L, T, R, B; }
}
'@
Add-Type -TypeDefinition $sig
[void][AC]::SetProcessDPIAware()

$shots = "$env:TEMP\pvz_sens_build\shots"
function Shot([string]$n) {
  $b = [Windows.Forms.Screen]::PrimaryScreen.Bounds
  $bmp = New-Object Drawing.Bitmap $b.Width, $b.Height
  $g = [Drawing.Graphics]::FromImage($bmp)
  $g.CopyFromScreen($b.X, $b.Y, 0, 0, $bmp.Size)
  $g.Dispose()
  $bmp.Save((Join-Path $shots $n), [Drawing.Imaging.ImageFormat]::Png)
  $bmp.Dispose(); "shot $n"
}
function Key([byte]$vk, [int]$w = 400) {
  [AC]::keybd_event($vk,0,0,[UIntPtr]::Zero); Start-Sleep -Milliseconds 60
  [AC]::keybd_event($vk,0,2,[UIntPtr]::Zero); Start-Sleep -Milliseconds $w
}

$game = Get-Process PlantsVsZombies -ErrorAction SilentlyContinue | Select-Object -First 1
if (-not $game) { 'NO GAME'; exit 1 }
$gw = $game.MainWindowHandle
if ([AC]::IsIconic($gw)) { [void][AC]::ShowWindow($gw,9); Start-Sleep -Milliseconds 700 }
[void][AC]::SetForegroundWindow($gw); Start-Sleep -Milliseconds 600

$c = New-Object AC+RECT; [void][AC]::GetClientRect($gw, [ref]$c)
$tl = New-Object AC+POINT; [void][AC]::ClientToScreen($gw, [ref]$tl)
$cw = $c.R; $ch = $c.B
"client ${cw}x${ch} at $($tl.X),$($tl.Y)"

$scale = 1.25 * [Math]::Min(1.0, [Math]::Max(0.70, $cw / 1200.0))
$pw = [int](540 * $scale + 0.5); $ph = [int](196 * $scale + 0.5)
$px = $tl.X + [int](($cw - $pw) / 2)
$py = $tl.Y + [int](56 * $scale + 0.5)
$tx0 = $px + [int](34*$scale+0.5) + [int](8*$scale)
$tx1 = $px + $pw - [int](34*$scale+0.5) - [int](8*$scale)
$ty  = $py + [int](104*$scale+0.5)
"panel ${pw}x${ph} at $px,$py   track $tx0..$tx1 y=$ty"

Shot 'acc1_before.png'
Key 0x76 700
Shot 'acc2_panel.png'

# click on the track at 2.00x  (t = ln(2/0.2)/ln(20))
$t = [Math]::Log(10.0) / [Math]::Log(20.0)
$cx = $tx0 + [int](($tx1 - $tx0) * $t)
"click $cx,$ty  (t=$([math]::Round($t,3)))"
[void][AC]::SetCursorPos($cx, $ty)
Start-Sleep -Milliseconds 300
[AC]::mouse_event(0x0002,0,0,0,[UIntPtr]::Zero)
Start-Sleep -Milliseconds 150
[AC]::mouse_event(0x0004,0,0,0,[UIntPtr]::Zero)
Start-Sleep -Milliseconds 700
Shot 'acc3_set.png'
Start-Sleep -Milliseconds 700
"expected ~2.00x"
$ini = Get-Content (Join-Path $Inner 'PvZ_MouseSensitivity.ini') -Raw
($ini -split "`r?`n" | Where-Object { $_ -match 'Sensitivity' })

Key 0x76 600     # close panel
"panels closed; measuring sensitivity"

$sx = $tl.X + [int]($cw * 0.30); $sy = $tl.Y + [int]($ch * 0.5)
$res = @()
for ($i = 0; $i -lt 3; $i++) {
  [void][AC]::SetForegroundWindow($gw)
  Start-Sleep -Milliseconds 350
  [void][AC]::SetCursorPos($sx, $sy)
  Start-Sleep -Milliseconds 300
  $p0 = New-Object AC+POINT; [void][AC]::GetCursorPos([ref]$p0)
  [AC]::mouse_event(1, 40, 0, 0, [UIntPtr]::Zero)
  Start-Sleep -Milliseconds 300
  $p1 = New-Object AC+POINT; [void][AC]::GetCursorPos([ref]$p1)
  $res += ($p1.X - $p0.X)
}
"deltas at current setting: [$($res -join ',')]  (1.00x baseline was 87)"
