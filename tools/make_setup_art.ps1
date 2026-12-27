# Draws the installer's pictures. branding\setup-side.png goes beside its first and last pages: glossy glass, the logo and a small dock.
Add-Type -AssemblyName PresentationCore, WindowsBase
$root = Split-Path $PSScriptRoot; $w = 164; $h = 314; $scale = 2.5
function Col([string]$c) { [Windows.Media.ColorConverter]::ConvertFromString($c) }
function Fade([string[]]$stops, [double]$x2 = 0, [double]$y2 = 1) {
  $b = [Windows.Media.LinearGradientBrush]::new(); $b.StartPoint = '0,0'; $b.EndPoint = [Windows.Point]::new($x2, $y2)
  foreach ($s in $stops) { $o, $c = $s.Split(' '); $b.GradientStops.Add([Windows.Media.GradientStop]::new((Col $c), [double]$o)) }; $b
}
function Box($x, $y, $bw, $bh) { [Windows.Rect]::new($x, $y, $bw, $bh) }
function Pen([string]$c, $t = 1) { [Windows.Media.Pen]::new([Windows.Media.SolidColorBrush]::new((Col $c)), $t) }
$v = [Windows.Media.DrawingVisual]::new(); [Windows.Media.RenderOptions]::SetBitmapScalingMode($v, 'HighQuality'); $d = $v.RenderOpen(); $d.PushTransform([Windows.Media.ScaleTransform]::new($scale, $scale))
$d.DrawRectangle((Fade '0 #FF0B2A44', '0.45 #FF1F6A9C', '0.75 #FF123F62', '1 #FF071A2B'), $null, (Box 0 0 $w $h))
$glow = [Windows.Media.RadialGradientBrush]::new((Col '#A07FD4FF'), (Col '#007FD4FF')); $d.DrawEllipse($glow, $null, [Windows.Point]::new(82, 120), 150, 120)
foreach ($s in @(-30, 34, '#26FFFFFF'), @(18, 12, '#1AFFFFFF'), @(66, 54, '#1FFFFFFF')) {       # the slanted light on Windows 7's glass
  $g = [Windows.Media.Geometry]::Parse("M$($s[0] + 90),0 L$($s[0] + 90 + $s[1]),0 L$($s[0] + $s[1] - 20),$h L$($s[0] - 20),$h Z"); $d.DrawGeometry((Fade "0 $($s[2])", '1 #05FFFFFF'), $null, $g)
}
$logo = [Windows.Media.Imaging.BitmapFrame]::Create([Uri]"$root\branding\stormdock.png"); $d.DrawRoundedRectangle([Windows.Media.SolidColorBrush]::new((Col '#50000000')), $null, (Box 35 77 94 94), 21, 21); $d.DrawImage($logo, (Box 37 75 90 90))
$d.DrawRoundedRectangle((Fade '0 #70FFFFFF', '0.48 #22FFFFFF', '0.5 #0AFFFFFF', '1 #30BFE6FF'), (Pen '#90FFFFFF' .8), (Box 12 250 140 40), 5, 5); $d.DrawRoundedRectangle($null, (Pen '#70001018' .8), (Box 11.2 249.2 141.6 41.6), 6, 6)
$x = 20; foreach ($c in @('#FF8FD3FF', '#FF1E78C8', '#FF0B4A86'), @('#FFFFD98A', '#FFE59A0D', '#FFA86400'), @('#FFB8F09A', '#FF4FA82C', '#FF256B10'), @('#FFFFA99C', '#FFD2402C', '#FF8A1A0C'), @('#FFD9C4FF', '#FF8456C8', '#FF4C2A8C')) {
  $z = $(if ($x -gt 60 -and $x -lt 80) { 30 } else { 21 }); $y = 283 - $z; $d.DrawRoundedRectangle((Fade "0 $($c[0])", "0.5 $($c[1])", "0.51 $($c[2])", "1 $($c[1])"), (Pen '#90000000' .7), (Box $x $y $z $z), 4, 4); $d.DrawRoundedRectangle((Fade '0 #C0FFFFFF', '1 #20FFFFFF'), $null, (Box ($x + 1.2) ($y + 1.2) ($z - 2.4) ($z * .44)), 3, 3); $x += $z + 3.5
}
$d.Close(); $b = [Windows.Media.Imaging.RenderTargetBitmap]::new([int]($w * $scale), [int]($h * $scale), 96, 96, [Windows.Media.PixelFormats]::Pbgra32); $b.Render($v)
$e = [Windows.Media.Imaging.PngBitmapEncoder]::new(); $e.Frames.Add([Windows.Media.Imaging.BitmapFrame]::Create($b)); $f = [IO.File]::Create("$root\branding\setup-side.png"); $e.Save($f); $f.Close()

# branding\setup-small.png, the logo in the corner of the other pages, with a little room around it
$v = [Windows.Media.DrawingVisual]::new(); [Windows.Media.RenderOptions]::SetBitmapScalingMode($v, 'HighQuality'); $d = $v.RenderOpen(); $d.DrawImage($logo, (Box 14 14 118 118)); $d.Close()
$b = [Windows.Media.Imaging.RenderTargetBitmap]::new(146, 146, 96, 96, [Windows.Media.PixelFormats]::Pbgra32); $b.Render($v)
$e = [Windows.Media.Imaging.PngBitmapEncoder]::new(); $e.Frames.Add([Windows.Media.Imaging.BitmapFrame]::Create($b)); $f = [IO.File]::Create("$root\branding\setup-small.png"); $e.Save($f); $f.Close()
