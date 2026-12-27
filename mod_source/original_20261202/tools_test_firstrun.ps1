param([string]$Inner = 'D:\Program Files (x86)\Plants_Vs_Zombies_V1.0.0.1051_EN\Plants_Vs_Zombies_V1.0.0.1051_EN')
Add-Type -TypeDefinition @'
using System; using System.Text; using System.Runtime.InteropServices;
public class TW {
  public delegate bool EnumProc(IntPtr h, IntPtr p);
  [DllImport("user32.dll")] public static extern bool EnumWindows(EnumProc cb, IntPtr p);
  [DllImport("user32.dll")] public static extern int GetClassName(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out R r);
  [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l);
  [StructLayout(LayoutKind.Sequential)] public struct R { public int L,T,Rr,B; }
}
'@
$Inner = $Inner
Get-Process PlantsVsZombies,植物大战僵尸-鼠标灵敏度,pvsens -ErrorAction SilentlyContinue | Stop-Process -Force -ErrorAction SilentlyContinue
Start-Sleep -Milliseconds 1200
Remove-Item (Join-Path $Inner 'PvZ_MouseSensitivity.ini') -ErrorAction SilentlyContinue
Remove-Item (Join-Path $Inner 'PvZ_MouseSensitivity.log') -ErrorAction SilentlyContinue

$h = Start-Process -FilePath (Join-Path $Inner '植物大战僵尸-鼠标灵敏度.exe') -WorkingDirectory $Inner -PassThru
$t0 = Get-Date
"helper started"
$seen = @()
for ($i = 0; $i -lt 60; $i++) {
  Start-Sleep -Milliseconds 250
  $found = @()
  $cb = [TW+EnumProc]{
    param($hw, $p)
    $sb = New-Object Text.StringBuilder 128
    [void][TW]::GetClassName($hw, $sb, 128)
    $cn = $sb.ToString()
    if ($cn -eq 'PvZSensToastWnd' -or $cn -eq 'PvZSensPanelWnd') {
      if ([TW]::IsWindowVisible($hw)) { $script:found += $cn }
    }
    return $true
  }
  [void][TW]::EnumWindows($cb, [IntPtr]::Zero)
  $el = [math]::Round(((Get-Date) - $t0).TotalSeconds, 2)
  if ($found.Count -gt 0) {
    $key = ($found -join '+')
    if ($seen.Count -eq 0 -or $seen[-1] -ne $key) { "t=${el}s visible: $key" }
    $seen += $key
  } elseif ($seen.Count -gt 0 -and $seen[-1] -ne '') {
    "t=${el}s all hidden"
    $seen += ''
  }
}
"total visible samples: " + ($seen | Where-Object { $_ -ne '' }).Count
"--- ini ---"
Get-Content (Join-Path $Inner 'PvZ_MouseSensitivity.ini') -Raw -ErrorAction SilentlyContinue
