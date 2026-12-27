param(
  [string]$GameExe  = 'D:\Program Files (x86)\Plants_Vs_Zombies_V1.0.0.1051_EN\Plants_Vs_Zombies_V1.0.0.1051_EN\PlantsVsZombies.exe',
  [string]$Helper   = "$env:TEMP\pvz_sens_build\src\pvsens.exe",
  [string]$ShotDir  = "$env:TEMP\pvz_sens_build\shots",
  [int]$Sens        = 100,
  [string[]]$Keys   = @('F7'),
  [int]$WaitAfterKey = 700,
  [switch]$NoGame
)
Add-Type -AssemblyName System.Drawing
$sig = @'
using System;
using System.Runtime.InteropServices;
public class U {
  [DllImport("user32.dll")] public static extern IntPtr FindWindow(string cls, string title);
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr h, int cmd);
  [DllImport("user32.dll")] public static extern void keybd_event(byte vk, byte scan, uint flags, UIntPtr extra);
  [DllImport("user32.dll")] public static extern bool SetCursorPos(int x, int y);
  [DllImport("user32.dll")] public static extern bool GetCursorPos(out POINT p);
  [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
  [DllImport("user32.dll")] public static extern int GetWindowText(IntPtr h, System.Text.StringBuilder sb, int n);
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
  [StructLayout(LayoutKind.Sequential)] public struct POINT { public int X, Y; }
  [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L, T, R, B; }
}
'@
Add-Type -TypeDefinition $sig
New-Item -ItemType Directory -Force -Path $ShotDir | Out-Null

$gameDir = Split-Path $GameExe
$helperDir = Split-Path $Helper

# config next to the helper
$ini = Join-Path $helperDir 'PvZ_MouseSensitivity.ini'
@"
[Settings]
Sensitivity=$Sens
Enabled=1
AutoLaunch=0
Debug=1
[Keys]
Open=F7
Down=F6
Up=F8
"@ | Set-Content -LiteralPath $ini -Encoding ASCII

$game = $null
if (-not $NoGame) {
  $game = Get-Process PlantsVsZombies -ErrorAction SilentlyContinue | Select-Object -First 1
  if (-not $game) {
    $game = Start-Process -FilePath $GameExe -WorkingDirectory $gameDir -PassThru
    "started game pid=$($game.Id)"
  } else { "game already running pid=$($game.Id)" }
  $deadline = (Get-Date).AddSeconds(30)
  while ((Get-Date) -lt $deadline) {
    $game.Refresh()
    if ($game.MainWindowHandle -ne 0) { break }
    Start-Sleep -Milliseconds 300
  }
  "game hwnd=0x{0:X} title='{1}'" -f [int64]$game.MainWindowHandle, $game.MainWindowTitle
  [void][U]::ShowWindow($game.MainWindowHandle, 9)
  [void][U]::SetForegroundWindow($game.MainWindowHandle)
  Start-Sleep -Milliseconds 600
}

# kill any previous helper
Get-Process pvsens -ErrorAction SilentlyContinue | Stop-Process -Force -ErrorAction SilentlyContinue
Start-Sleep -Milliseconds 200
$h = Start-Process -FilePath $Helper -WorkingDirectory $helperDir -PassThru
"helper pid=$($h.Id)"
Start-Sleep -Milliseconds 1500

if (-not $NoGame) {
  [void][U]::SetForegroundWindow($game.MainWindowHandle)
  Start-Sleep -Milliseconds 400
}

foreach ($k in $Keys) {
  $vk = 0
  if ($k -match '^F(\d+)$') { $vk = 0x6F + [int]$Matches[1] }
  elseif ($k.Length -eq 1) { $vk = [int][char]$k.ToUpper() }
  if ($vk -eq 0) { "unknown key $k"; continue }
  [U]::keybd_event([byte]$vk, 0, 0, [UIntPtr]::Zero)
  Start-Sleep -Milliseconds 60
  [U]::keybd_event([byte]$vk, 0, 2, [UIntPtr]::Zero)
  "sent key $k (vk=0x{0:X2})" -f $vk
  Start-Sleep -Milliseconds 250
}
Start-Sleep -Milliseconds $WaitAfterKey

# desktop screenshot (captures layered overlay windows too)
Add-Type -AssemblyName System.Windows.Forms
$b = [System.Windows.Forms.Screen]::PrimaryScreen.Bounds
$bmp = New-Object Drawing.Bitmap $b.Width, $b.Height
$g = [Drawing.Graphics]::FromImage($bmp)
$g.CopyFromScreen($b.X, $b.Y, 0, 0, $bmp.Size)
$g.Dispose()
$name = 'shot_' + (($Keys -join '_')) + '_' + $Sens + '.png'
$path = Join-Path $ShotDir $name
$bmp.Save($path, [Drawing.Imaging.ImageFormat]::Png)
$bmp.Dispose()
"saved $path"

$p2 = New-Object U+POINT
[void][U]::GetCursorPos([ref]$p2)
"cursor=($($p2.X),$($p2.Y)) foreground=0x{0:X}" -f [int64][U]::GetForegroundWindow()

Get-Content $ini -Raw
$log = [IO.Path]::ChangeExtension($ini, '.log')
if (Test-Path $log) { "--- log ---"; Get-Content $log -Raw }
