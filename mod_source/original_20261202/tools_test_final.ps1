param([string]$Inner = 'D:\Program Files (x86)\Plants_Vs_Zombies_V1.0.0.1051_EN\Plants_Vs_Zombies_V1.0.0.1051_EN')
Add-Type -AssemblyName System.Drawing
Add-Type -AssemblyName System.Windows.Forms
Add-Type -TypeDefinition @'
using System; using System.Runtime.InteropServices;
public class FA {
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
[void][FA]::SetProcessDPIAware()
$exe = Join-Path $Inner ([IO.Path]::GetFileName((Get-ChildItem $Inner -Filter '*.exe' | Where-Object { $_.Name -like '*鼠标*' } | Select-Object -First 1).FullName))
"helper: $exe"
$shots = "$env:TEMP\pvz_sens_build\shots"
function Shot([string]$n) {
  $b = [Windows.Forms.Screen]::PrimaryScreen.Bounds
  $bmp = New-Object Drawing.Bitmap $b.Width, $b.Height
  $g = [Drawing.Graphics]::FromImage($bmp); $g.CopyFromScreen($b.X,$b.Y,0,0,$bmp.Size); $g.Dispose()
  $bmp.Save((Join-Path $shots $n), [Drawing.Imaging.ImageFormat]::Png); $bmp.Dispose(); "shot $n"
}
function Key([byte]$vk,[int]$w=450){ [FA]::keybd_event($vk,0,0,[UIntPtr]::Zero); Start-Sleep -Milliseconds 60; [FA]::keybd_event($vk,0,2,[UIntPtr]::Zero); Start-Sleep -Milliseconds $w }

Get-Process PlantsVsZombies,植物大战僵尸-鼠标灵敏度 -ErrorAction SilentlyContinue | Stop-Process -Force -ErrorAction SilentlyContinue
Start-Sleep -Milliseconds 1200
Remove-Item (Join-Path $Inner 'PvZ_MouseSensitivity.ini') -ErrorAction SilentlyContinue

# ---------- TEST 1: -watch mode must NOT launch the game ----------
"=== TEST 1: -watch ==="
$w = Start-Process -FilePath $exe -ArgumentList '-watch' -WorkingDirectory $Inner -PassThru
Start-Sleep -Seconds 5
$w.Refresh()
"helper alive=$(-not $w.HasExited); game launched=$([bool](Get-Process PlantsVsZombies -ErrorAction SilentlyContinue))"
Stop-Process -Id $w.Id -Force -ErrorAction SilentlyContinue
Start-Sleep -Milliseconds 800

# ---------- TEST 2: normal run auto-launches, F7 panel, slider ----------
"`n=== TEST 2: normal run ==="
$h = Start-Process -FilePath $exe -WorkingDirectory $Inner -PassThru
Write-Host "waiting for game..."
for ($i=0; $i -lt 40; $i++) {
  Start-Sleep -Milliseconds 500
  $g = Get-Process PlantsVsZombies -ErrorAction SilentlyContinue | Select-Object -First 1
  if ($g -and $g.MainWindowHandle -ne 0) { break }
}
if (-not $g) { 'GAME DID NOT START'; exit 1 }
"game pid=$($g.Id) hwnd=0x{0:X}" -f [int64]$g.MainWindowHandle
Start-Sleep -Seconds 3
$gw = $g.MainWindowHandle
if ([FA]::IsIconic($gw)) { [void][FA]::ShowWindow($gw,9); Start-Sleep -Milliseconds 700 }
[void][FA]::SetForegroundWindow($gw); Start-Sleep -Milliseconds 800

$c = New-Object FA+RECT; [void][FA]::GetClientRect($gw, [ref]$c)
$tl = New-Object FA+POINT; [void][FA]::ClientToScreen($gw, [ref]$tl)
$cw=$c.R; $ch=$c.B
"client ${cw}x${ch} at $($tl.X),$($tl.Y)"
$scale = 1.25 * [Math]::Min(1.0,[Math]::Max(0.70,$cw/1200.0))
$pw=[int](540*$scale+0.5); $ph=[int](196*$scale+0.5)
$px=$tl.X+[int](($cw-$pw)/2); $py=$tl.Y+[int](56*$scale+0.5)
$tx0=$px+[int](34*$scale+0.5)+[int](8*$scale); $tx1=$px+$pw-[int](34*$scale+0.5)-[int](8*$scale)
$ty=$py+[int](104*$scale+0.5)
"expect panel ${pw}x${ph} at $px,$py; track $tx0..$tx1 y=$ty"

Key 0x76 800
Shot 'final_panel_1x.png'

$t = [Math]::Log(15.0)/[Math]::Log(20.0)   # ~1.50x
$cx = $tx0 + [int](($tx1-$tx0)*$t)
[void][FA]::SetCursorPos($cx, $ty); Start-Sleep -Milliseconds 300
[FA]::mouse_event(0x0002,0,0,0,[UIntPtr]::Zero); Start-Sleep -Milliseconds 140
[FA]::mouse_event(0x0004,0,0,0,[UIntPtr]::Zero); Start-Sleep -Milliseconds 800
Shot 'final_panel_150.png'
"ini now: " + ((Get-Content (Join-Path $Inner 'PvZ_MouseSensitivity.ini') -Raw) -split "`r?`n" | Where-Object { $_ -match '^Sensitivity' })

Key 0x76 700
$sx=$tl.X+[int]($cw*0.30); $sy=$tl.Y+[int]($ch*0.5)
$res=@()
for($i=0;$i -lt 3;$i++){
  [void][FA]::SetForegroundWindow($gw); Start-Sleep -Milliseconds 300
  [void][FA]::SetCursorPos($sx,$sy); Start-Sleep -Milliseconds 300
  $p0=New-Object FA+POINT; [void][FA]::GetCursorPos([ref]$p0)
  [FA]::mouse_event(1,40,0,0,[UIntPtr]::Zero); Start-Sleep -Milliseconds 300
  $p1=New-Object FA+POINT; [void][FA]::GetCursorPos([ref]$p1)
  $res += ($p1.X-$p0.X)
}
"deltas at 1.50x: [$($res -join ',')]   (physical baseline is ~109)"
"deltas at 1.00x would be ~109; 1.50x expects ~163"
