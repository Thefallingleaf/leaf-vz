Add-Type -AssemblyName System.Drawing
$dir='D:\Program Files (x86)\Plants_Vs_Zombies_V1.0.0.1051_EN\Plants_Vs_Zombies_V1.0.0.1051_EN\PvZ_Tools_v2.6.0\63063904\data'
$txt=[Text.Encoding]::GetEncoding(1252).GetString([IO.File]::ReadAllBytes("$dir\DwarvenTodcraft18.txt"))
$chars=[regex]::Matches($txt.Substring(0,$txt.IndexOf('Define WidthList')), "'(.)'") | ForEach-Object { $_.Groups[1].Value }
$widths=[regex]::Matches($txt.Substring($txt.IndexOf('Define WidthList')), '(\d+)') | ForEach-Object { [int]$_.Groups[1].Value }
"chars=$($chars.Count) widths=$($widths.Count) sum=$((($widths) | Measure-Object -Sum).Sum)"
"first 20 chars: " + (($chars | Select-Object -First 20) -join '')
$bmp=[Drawing.Bitmap]::new("$dir\DwarvenTodcraft18.png")
"png: $($bmp.Width)x$($bmp.Height) fmt=$($bmp.PixelFormat)"
# sample colors
$colors=@{}
for($y=0;$y -lt 28;$y+=3){ for($x=0;$x -lt 200;$x+=2){ $c=$bmp.GetPixel($x,$y); $k="$($c.R),$($c.G),$($c.B),$($c.A)"; if($colors.ContainsKey($k)){$colors[$k]++}else{$colors[$k]=1} } }
$colors.GetEnumerator() | Sort-Object Value -Descending | Select-Object -First 12 | ForEach-Object { "  $($_.Key)  x$($_.Value)" }
$bmp.Dispose()
