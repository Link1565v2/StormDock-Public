# Draws the icons from the shapes in branding\stormdock.svg, each size from its lines: a D cut by the storm bolt, with nothing in the gap between them.
# stormdock.ico has the white D, for dark backgrounds; stormdock-dark.ico the black one, for light ones. Up to 24 dots the bolt is a stouter one that fits the grid.
# stormdock-square.ico and .png: the white D on a near-black rounded square. It is the program's own icon, for files, shortcuts and the Start menu, which can be on anything.
Add-Type -AssemblyName PresentationCore, WindowsBase
$root = Split-Path $PSScriptRoot; [xml]$svg = Get-Content "$root\branding\stormdock.svg"
$letter = $svg.SelectSingleNode("//*[@id='d']").d; $bolt = $svg.SelectSingleNode("//*[@id='bolt']").d; $smallBolt = 'M5 0H8.8L6.5 4.3H9.4L2 12.6L4 7.2H1.2Z'
function Brush([string]$c) { [Windows.Media.SolidColorBrush]::new([Windows.Media.ColorConverter]::ConvertFromString($c)) }
function Shape([string]$d, $kx, $ky, $x, $y, $gap = 0) {       # gap: also the space around it, in the shape's own units
  $g = [Windows.Media.Geometry]::Parse("F1 $d").Clone()
  if ($gap) { $pen = [Windows.Media.Pen]::new([Windows.Media.Brushes]::Black, $gap); $pen.MiterLimit = 4; $g = [Windows.Media.CombinedGeometry]::new('Union', $g, $g.GetWidenedPathGeometry($pen, .01, 'Absolute')) }
  $g.Transform = [Windows.Media.MatrixTransform]::new($kx, 0, 0, $ky, $x, $y); $g
}
function Save-Icon([string]$Ink, [string]$Name, [switch]$Square) {
  $pngs = foreach ($n in 16,20,24,28,32,40,48,64,96,128,256) {
    $v = [Windows.Media.DrawingVisual]::new(); $d = $v.RenderOpen(); $d.PushTransform([Windows.Media.ScaleTransform]::new($n/256, $n/256))
    if ($Square) {
      $d.DrawRoundedRectangle((Brush '#1C1A16'), $null, [Windows.Rect]::new(0, 0, 256, 256), 51.2, 51.2); $dot = 256/$n
      if ($n -le 48) {      # the D and the bolt's top on whole dots, the bolt's tip a little below the D
        $m = [math]::Max(2, [math]::Round($n*.13)); $wide = $n - 2*$m; $tip = [math]::Max(1, [math]::Round($n*.03)); $x = $m*$dot; $kx = $wide*$dot/440; $ky = ($wide - $tip)*$dot/438
        $l = Shape $letter $kx $ky $x $x
        if ($n -le 24) { $bx = $wide*$dot/16.5; $by = $wide*$dot/12.6; $at = $x + $wide*$dot*.105; $b = Shape $smallBolt $bx $by $at $x; $hole = Shape $smallBolt $bx $by $at $x 2.4 }
        else { $k = $wide*$dot/457; $b = Shape $bolt $k $k ($x - 60*$k) $x; $hole = Shape $bolt $k $k ($x - 60*$k) $x 44 }
      } else { $l = Shape $letter .403 .403 39.3 35.8; $b = Shape $bolt .403 .403 15.1 35.8; $hole = Shape $bolt .403 .403 15.1 35.8 40 }
    }
    elseif ($n -le 24) { $l = Shape $letter .5479 .5479 0 0; $b = Shape $smallBolt 14.6 20.3 26 0; $hole = Shape $smallBolt 14.6 20.3 26 0 2 }
    elseif ($n -le 48) { $l = Shape $letter .5479 .5479 0 0; $b = Shape $bolt .5479 .5479 -32.9 0; $hole = Shape $bolt .5479 .5479 -32.9 0 40 }      # starts on a whole dot
    else { $l = Shape $letter .545 .545 8 4; $b = Shape $bolt .545 .545 -24.7 4; $hole = Shape $bolt .545 .545 -24.7 4 40 }
    $d.DrawGeometry((Brush $Ink), $null, [Windows.Media.CombinedGeometry]::new('Exclude', $l, $hole)); $d.DrawGeometry((Brush '#E5A00D'), $null, $b)
    $d.Close(); $t = [Windows.Media.Imaging.RenderTargetBitmap]::new($n,$n,96,96,[Windows.Media.PixelFormats]::Pbgra32); $t.Render($v); $e = [Windows.Media.Imaging.PngBitmapEncoder]::new(); $e.Frames.Add([Windows.Media.Imaging.BitmapFrame]::Create($t)); $m = [IO.MemoryStream]::new(); $e.Save($m); ,@($n, $m.ToArray())
  }
  $o = [IO.MemoryStream]::new(); $w = [IO.BinaryWriter]::new($o); $w.Write([uint16]0); $w.Write([uint16]1); $w.Write([uint16]$pngs.Count); $at = 6 + 16*$pngs.Count
  foreach ($p in $pngs) { $s = [byte]($p[0] % 256); $w.Write($s); $w.Write($s); $w.Write([uint16]0); $w.Write([uint16]1); $w.Write([uint16]32); $w.Write([uint32]$p[1].Length); $w.Write([uint32]$at); $at += $p[1].Length }
  foreach ($p in $pngs) { $w.Write([byte[]]$p[1]) }; [IO.File]::WriteAllBytes("$root\branding\$Name.ico", $o.ToArray()); if ($Name -ne 'stormdock-dark') { [IO.File]::WriteAllBytes("$root\branding\$Name.png", $pngs[-1][1]) }
}
Save-Icon '#FFFFFF' 'stormdock'; Save-Icon '#1C1A16' 'stormdock-dark'; Save-Icon '#FFFFFF' 'stormdock-square' -Square
