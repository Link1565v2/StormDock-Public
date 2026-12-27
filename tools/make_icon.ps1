# Draws branding\stormdock.ico from the shapes in stormdock.svg, each size from its lines. Small sizes get a plainer dock row.
Add-Type -AssemblyName PresentationCore, WindowsBase
$root = Split-Path $PSScriptRoot; [xml]$svg = Get-Content "$root\branding\stormdock.svg"
$paths = $svg.svg.g[0].path; $white = [Windows.Media.Brushes]::White
$dark = [Windows.Media.SolidColorBrush]::new([Windows.Media.Color]::FromRgb(0x1C,0x1A,0x16)); $orange = [Windows.Media.SolidColorBrush]::new([Windows.Media.Color]::FromRgb(0xE5,0xA0,0x0D))
$pngs = foreach ($n in 16,20,24,32,40,48,64,128,256) {
  $v = [Windows.Media.DrawingVisual]::new(); $d = $v.RenderOpen(); $d.PushTransform([Windows.Media.ScaleTransform]::new($n/256, $n/256)); $d.DrawRoundedRectangle($dark, $null, [Windows.Rect]::new(0,0,256,256), 56, 56)
  $small = $n -lt 40; $k = $(if ($small) {.37} else {.33}); $x = $(if ($small) {54} else {62}); $y = $(if ($small) {14} else {24})
  $d.PushTransform([Windows.Media.MatrixTransform]::new($k,0,0,$k,$x,$y)); $d.DrawGeometry($white, $null, [Windows.Media.Geometry]::Parse('F1 ' + $paths[0].d)); $d.DrawGeometry($orange, $null, [Windows.Media.Geometry]::Parse('F1 ' + $paths[1].d)); $d.Pop()
  if ($small) { foreach ($r in @(34,48),@(104,48),@(174,48)) { $d.DrawRoundedRectangle($white, $null, [Windows.Rect]::new($r[0],196,$r[1],40), 8, 8) } }
  else { foreach ($r in $svg.svg.g[1].rect) { $d.DrawRoundedRectangle($white, $null, [Windows.Rect]::new([double]$r.x,[double]$r.y,[double]$r.width,[double]$r.height), [double]$r.rx, [double]$r.rx) } }
  $d.Close(); $b = [Windows.Media.Imaging.RenderTargetBitmap]::new($n,$n,96,96,[Windows.Media.PixelFormats]::Pbgra32); $b.Render($v); $e = [Windows.Media.Imaging.PngBitmapEncoder]::new(); $e.Frames.Add([Windows.Media.Imaging.BitmapFrame]::Create($b)); $m = [IO.MemoryStream]::new(); $e.Save($m); ,@($n, $m.ToArray())
}
$o = [IO.MemoryStream]::new(); $w = [IO.BinaryWriter]::new($o); $w.Write([uint16]0); $w.Write([uint16]1); $w.Write([uint16]$pngs.Count); $at = 6 + 16*$pngs.Count
foreach ($p in $pngs) { $s = [byte]($p[0] % 256); $w.Write($s); $w.Write($s); $w.Write([uint16]0); $w.Write([uint16]1); $w.Write([uint16]32); $w.Write([uint32]$p[1].Length); $w.Write([uint32]$at); $at += $p[1].Length }
foreach ($p in $pngs) { $w.Write([byte[]]$p[1]) }; [IO.File]::WriteAllBytes("$root\branding\stormdock.ico", $o.ToArray()); [IO.File]::WriteAllBytes("$root\branding\stormdock.png", $pngs[-1][1])
