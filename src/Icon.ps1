$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Drawing
$root=(Split-Path $PSScriptRoot -Parent)
$chunks=@()
$sizes= @(16,24,32,48,64,128,256)
foreach ($s in $sizes) {
  $bmp = [Drawing.Bitmap]::new($s,$s)
  $g=[Drawing.Graphics]::FromImage($bmp)
  $g.SmoothingMode = 'AntiAlias'
  $g.ScaleTransform($s/128.0,$s/128.0)
  $path=[Drawing.Drawing2D.GraphicsPath]::new()
  $path.AddArc(4,4,38,38,180,90)
  $path.AddArc(86,4,38,38,270,90)
  $path.AddArc(86,86,38,38,0,90)
  $path.AddArc(4,86,38,38,90,90)
  $path.CloseFigure()
  $g.FillPath([Drawing.SolidBrush]::new([Drawing.Color]::FromArgb(246,238,213)),$path)
  $g.SetClip($path)
  $g.FillEllipse([Drawing.SolidBrush]::new([Drawing.Color]::FromArgb(192,60,37)),55,19,43,43)
  $mid=[Drawing.SolidBrush]::new([Drawing.Color]::FromArgb(126,148,138))
  $g.FillPolygon($mid,[Drawing.Point[]]@(@(0,57),@(22,43),@(65,79),@(95,60),@(133,52),@(130,135),@(0,130) | ForEach-Object { [Drawing.Point]::new($_[0],$_[1]) }))
  $dark=[Drawing.SolidBrush]::new([Drawing.Color]::FromArgb(21,52,54))
  $g.FillPolygon($dark,[Drawing.Point[]]@(@(0,91),@(32,77),@(46,63),@(77,91),@(92,86),@(117,70),@(130,74),@(130,135),@(0,130) | ForEach-Object { [Drawing.Point]::new($_[0],$_[1]) }))
  $p=[Drawing.Pen]::new([Drawing.Color]::Ivory,3)
  $g.DrawBezier($p,18,114,98,82,35,116,90,92)
  $out=[IO.MemoryStream]::new()
  $bmp.Save($out,[Drawing.Imaging.ImageFormat]::Png)
  $chunks+=,($out.ToArray())
  $out.Dispose()
  $g.Dispose()
  $bmp.Dispose()
}
$f=[IO.BinaryWriter]::new([IO.File]::Create("$root\art\Moshi.ico"))
$f.Write([UInt16]0)
$f.Write([UInt16]1)
$f.Write([UInt16]$sizes.Length)
$pos=6+16*$sizes.Length
for ($i=0; $i -lt $sizes.Length; $i++) {
 $f.Write([byte]($sizes[$i]%256))
 $f.Write([byte]($sizes[$i]%256))
 $f.Write([UInt16]0)
 $f.Write([UInt16]1)
 $f.Write([UInt16]32)
 $f.Write([int]$chunks[$i].Length)
 $f.Write([int]$pos)
 $pos+=$chunks[$i].Length
}
foreach ($chunk in $chunks){$f.Write([byte[]]$chunk)}
$f.Dispose()
