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
function Pack-Icon($pngs, [string]$Name) {
  $o = [IO.MemoryStream]::new(); $w = [IO.BinaryWriter]::new($o); $w.Write([uint16]0); $w.Write([uint16]1); $w.Write([uint16]$pngs.Count); $at = 6 + 16*$pngs.Count
  foreach ($p in $pngs) { $s = [byte]($p[0] % 256); $w.Write($s); $w.Write($s); $w.Write([uint16]0); $w.Write([uint16]1); $w.Write([uint16]32); $w.Write([uint32]$p[1].Length); $w.Write([uint32]$at); $at += $p[1].Length }
  foreach ($p in $pngs) { $w.Write([byte[]]$p[1]) }; [IO.File]::WriteAllBytes("$root\branding\$Name.ico", $o.ToArray())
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
  Pack-Icon $pngs $Name; if ($Name -ne 'stormdock-dark') { [IO.File]::WriteAllBytes("$root\branding\$Name.png", $pngs[-1][1]) }
}
Save-Icon '#FFFFFF' 'stormdock'; Save-Icon '#1C1A16' 'stormdock-dark'; Save-Icon '#FFFFFF' 'stormdock-square' -Square
# stormdock-note.ico: the large picture on StormDock's notes, the same shapes in glass
function Tint($c){ [Windows.Media.ColorConverter]::ConvertFromString($c) }
function Down($stops){ $g=[Windows.Media.LinearGradientBrush]::new(); $g.StartPoint='0,0'; $g.EndPoint='0,1'; foreach($s in $stops){ $g.GradientStops.Add([Windows.Media.GradientStop]::new((Tint $s[0]),$s[1])) }; $g }
function Glow($c,$x,$y,$rx,$ry){ $g=[Windows.Media.RadialGradientBrush]::new(); $g.Center="$x,$y"; $g.GradientOrigin="$x,$y"; $g.RadiusX=$rx; $g.RadiusY=$ry; $g.GradientStops.Add([Windows.Media.GradientStop]::new((Tint $c),0)); $g.GradientStops.Add([Windows.Media.GradientStop]::new((Tint ('#00'+$c.Substring(3))),1)); $g }
function Paint-Note($n){
 $v=[Windows.Media.DrawingVisual]::new(); $d=$v.RenderOpen(); $d.PushTransform([Windows.Media.ScaleTransform]::new($n/256,$n/256)); $r=[Windows.Rect]::new(3,3,250,250)
 $d.DrawRoundedRectangle((Down @(@('#4A4438',0),@('#2A261E',.48),@('#141210',.52),@('#241D10',1))),$null,$r,52,52)
 $clip=[Windows.Media.RectangleGeometry]::new($r,52,52); $d.PushClip($clip)
 $d.DrawRectangle((Glow '#B0F0A81C' .5 1.02 .75 .55),$null,[Windows.Rect]::new(0,0,256,256))
 $k=.4; $all=(Shape $letter $k $k 0 0).Bounds; $kb=$k*$all.Height/(Shape $bolt $k $k 0 0).Bounds.Height; $bx=-60*$kb      # the bolt is as tall as the D, so nothing hangs out below
 $lx=128-$all.X-$all.Width/2; $ly=128-$all.Y-$all.Height/2; $b=Shape $bolt $kb $kb ($lx+$bx) $ly; $hole=Shape $bolt $kb $kb ($lx+$bx) $ly 44; $l=[Windows.Media.CombinedGeometry]::new('Exclude',(Shape $letter $k $k $lx $ly),$hole)
 $d.PushTransform([Windows.Media.TranslateTransform]::new(0,5)); $d.PushOpacity(.45); $d.DrawGeometry([Windows.Media.Brushes]::Black,$null,$l); $d.DrawGeometry([Windows.Media.Brushes]::Black,$null,$b); $d.Pop(); $d.Pop()
 $d.DrawGeometry((Down @(@('#FFFFFF',0),@('#F4F4F2',.47),@('#CFCFCB',.53),@('#F2F2EE',1))),$null,$l)
 $d.DrawGeometry((Down @(@('#FFE28A',0),@('#FBC02D',.45),@('#E08E00',.55),@('#FFB82E',1))),[Windows.Media.Pen]::new([Windows.Media.SolidColorBrush]::new((Tint '#FFF0B8')),1.5),$b)
 $sh=[Windows.Media.Geometry]::Parse('M0 0H256V104C190 128 66 128 0 104Z'); $d.DrawGeometry((Down @(@('#58FFFFFF',0),@('#14FFFFFF',1))),$null,$sh); $d.Pop()
 $d.DrawRoundedRectangle($null,[Windows.Media.Pen]::new((Down @(@('#C8FFFFFF',0),@('#50FFFFFF',.5),@('#90F0B030',1))),4),[Windows.Rect]::new(5,5,246,246),50,50)
 $d.Close(); $t=[Windows.Media.Imaging.RenderTargetBitmap]::new($n,$n,96,96,[Windows.Media.PixelFormats]::Pbgra32); $t.Render($v); $e=[Windows.Media.Imaging.PngBitmapEncoder]::new(); $e.Frames.Add([Windows.Media.Imaging.BitmapFrame]::Create($t)); $m=[IO.MemoryStream]::new(); $e.Save($m); ,$m.ToArray() }
Pack-Icon $(foreach ($n in 32,40,48,60,72,84,96,120,144,192,256) { ,@($n, (Paint-Note $n)) }) 'stormdock-note'
