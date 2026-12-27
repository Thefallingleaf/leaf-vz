Add-Type -AssemblyName System.Drawing
function Get-Pixels([string]$path) {
  $bmp = [Drawing.Bitmap]::new($path)
  $w = $bmp.Width; $h = $bmp.Height
  $rect = [Drawing.Rectangle]::new(0,0,$w,$h)
  $data = $bmp.LockBits($rect, [Drawing.Imaging.ImageLockMode]::ReadOnly, [Drawing.Imaging.PixelFormat]::Format32bppArgb)
  $bytes = New-Object byte[] ($data.Stride * $h)
  [Runtime.InteropServices.Marshal]::Copy($data.Scan0, $bytes, 0, $bytes.Length)
  $bmp.UnlockBits($data)
  $stride = $data.Stride
  $bmp.Dispose()
  return @{ W=$w; H=$h; S=$stride; B=$bytes }
}
function Find-Yellow($img, $x0, $y0, $x1, $y1) {
  $minX=1e9; $minY=1e9; $maxX=-1; $maxY=-1; $n=0
  for ($y=$y0; $y -lt $y1; $y++) {
    $row = $y * $img.S
    for ($x=$x0; $x -lt $x1; $x++) {
      $i = $row + $x*4
      $b = $img.B[$i]; $g = $img.B[$i+1]; $r = $img.B[$i+2]
      if ($r -gt 200 -and $g -gt 150 -and $b -lt 110 -and ($r - $b) -gt 110) {
        if ($x -lt $minX) { $minX = $x }; if ($x -gt $maxX) { $maxX = $x }
        if ($y -lt $minY) { $minY = $y }; if ($y -gt $maxY) { $maxY = $y }
        $n++
      }
    }
  }
  if ($n -eq 0) { return $null }
  return @{ X=$minX; Y=$minY; W=($maxX-$minX+1); H=($maxY-$minY+1); N=$n }
}

$mu = Get-Pixels 'D:\Program Files (x86)\Plants_Vs_Zombies_V1.0.0.1051_EN\Plants_Vs_Zombies_V1.0.0.1051_EN\PvZ_Tools_v2.6.0\63063904\images\options_menuback.jpg'
$s1 = Find-Yellow $mu 120 0 320 120
"menuback yellow(banner?) = $($s1 | Out-String)"
# banner is yellow too; isolate the skull: it is above the banner, y<70
$s1b = Find-Yellow $mu 150 0 290 75
"menuback skull = $($s1b | Out-String)"

$sc = Get-Pixels "$env:TEMP\pvz_sens_build\shots\options.png"
$s2 = Find-Yellow $sc 600 100 1400 300
"screen  skull = $($s2 | Out-String)"

if ($s1b -and $s2) {
  $sx = $s2.W / $s1b.W
  $sy = $s2.H / $s1b.H
  "scale x=$([math]::Round($sx,4)) y=$([math]::Round($sy,4))"
  $ox = $s2.X - $s1b.X * $sx
  $oy = $s2.Y - $s1b.Y * $sy
  "dialog origin on screen = $([math]::Round($ox,1)), $([math]::Round($oy,1))"
  "canvas size = $([math]::Round(2560/$sx,1)) x $([math]::Round(1440/$sy,1))"
}
