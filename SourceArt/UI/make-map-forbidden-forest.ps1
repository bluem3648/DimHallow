param([string]$Src, [string]$Out)
# Builds the Forbidden Forest loading picture from the title backdrop:
# a tighter, mirrored crop on the cabin and trail, a colder green grade, low fog and a heavy vignette.
Add-Type -AssemblyName System.Drawing
$W = 1920; $H = 1080
$img = [System.Drawing.Bitmap]::FromFile($Src)
$bmp = New-Object System.Drawing.Bitmap $W, $H
$g = [System.Drawing.Graphics]::FromImage($bmp)
$g.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
$g.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::HighQuality

# crop on the cabin, fence and wet trail, mirrored so the cabin sits left of centre
$cw = 1100; $ch = [int]($cw * 9 / 16)
$cx = 560; $cy = 150
$crop = New-Object System.Drawing.Rectangle $cx, $cy, $cw, $ch
$cm = New-Object System.Drawing.Imaging.ColorMatrix
# desaturate toward a cold moss green, a bit darker
$lr = 0.2126; $lg = 0.7152; $lb = 0.0722; $sat = 0.45
$k = 1 - $sat; $gain = @(0.86, 0.98, 0.92); $lum = @($lr, $lg, $lb)
for ($i = 0; $i -lt 3; $i++) { for ($j = 0; $j -lt 3; $j++) { $v = $lum[$i] * $k; if ($i -eq $j) { $v += $sat }; $cm.set_Item($i, $j, [single]($v * $gain[$j])) } }
$cm.set_Item(3, 3, [single]1); $cm.set_Item(4, 4, [single]1)
$cm.set_Item(4, 0, [single]0.004); $cm.set_Item(4, 1, [single]0.012); $cm.set_Item(4, 2, [single]0.012)
$ia = New-Object System.Drawing.Imaging.ImageAttributes
$ia.SetColorMatrix($cm)
$g.TranslateTransform($W, 0); $g.ScaleTransform(-1, 1)
$g.DrawImage($img, (New-Object System.Drawing.Rectangle 0, 0, $W, $H), $cx, $cy, $cw, $ch, [System.Drawing.GraphicsUnit]::Pixel, $ia)
$g.ResetTransform()

# low fog over the trail
$fogRect = New-Object System.Drawing.Rectangle 0, ([int]($H*0.45)), $W, ([int]($H*0.35))
$fogBr = New-Object System.Drawing.Rectangle 0, ($fogRect.Y - 4), $W, ($fogRect.Height + 8); $fog = New-Object System.Drawing.Drawing2D.LinearGradientBrush $fogBr, ([System.Drawing.Color]::FromArgb(0, 150, 168, 160)), ([System.Drawing.Color]::FromArgb(0, 150, 168, 160)), 90
$blend = New-Object System.Drawing.Drawing2D.ColorBlend 3
$blend.Colors = @([System.Drawing.Color]::FromArgb(0, 150, 168, 160), [System.Drawing.Color]::FromArgb(46, 150, 168, 160), [System.Drawing.Color]::FromArgb(0, 150, 168, 160))
$blend.Positions = @([single]0, [single]0.55, [single]1)
$fog.InterpolationColors = $blend
$g.FillRectangle($fog, $fogRect)

# dark bottom so the frame line and text read, and a heavy round vignette
$bot = New-Object System.Drawing.Rectangle 0, ([int]($H*0.62)), $W, ([int]($H*0.38)+2)
$bbr = New-Object System.Drawing.Rectangle 0, ($bot.Y - 4), $W, ($bot.Height + 8); $bb = New-Object System.Drawing.Drawing2D.LinearGradientBrush $bbr, ([System.Drawing.Color]::FromArgb(0, 4, 6, 6)), ([System.Drawing.Color]::FromArgb(200, 4, 6, 6)), 90
$g.FillRectangle($bb, $bot)
$path = New-Object System.Drawing.Drawing2D.GraphicsPath
$path.AddEllipse(-[int]($W*0.25), -[int]($H*0.3), [int]($W*1.5), [int]($H*1.6))
$vg = New-Object System.Drawing.Drawing2D.PathGradientBrush $path
$vg.CenterPoint = New-Object System.Drawing.PointF ([single]($W*0.45)), ([single]($H*0.45))
$vg.CenterColor = [System.Drawing.Color]::FromArgb(0, 0, 0, 0)
$vg.SurroundColors = @([System.Drawing.Color]::FromArgb(255, 0, 0, 0))
$vb = New-Object System.Drawing.Drawing2D.Blend 3
$vb.Factors = @([single]0, [single]0.75, [single]1); $vb.Positions = @([single]0, [single]0.45, [single]1)
$vg.Blend = $vb
$g.FillRectangle((New-Object System.Drawing.SolidBrush ([System.Drawing.Color]::Black)), -1, -1, 0, 0)
$g.FillPath($vg, $path)
$edge = New-Object System.Drawing.Region (New-Object System.Drawing.Rectangle 0, 0, $W, $H)
$edge.Exclude($path); $g.FillRegion((New-Object System.Drawing.SolidBrush ([System.Drawing.Color]::Black)), $edge)

# light film grain
$rnd = New-Object System.Random 7
for ($k = 0; $k -lt 60000; $k++) {
	$x = $rnd.Next($W); $y = $rnd.Next($H); $v = $rnd.Next(18, 60)
	$c = $bmp.GetPixel($x, $y)
	$d = if ($rnd.Next(2) -eq 0) { $v / 6 } else { -$v / 6 }
	$bmp.SetPixel($x, $y, [System.Drawing.Color]::FromArgb([Math]::Max(0,[Math]::Min(255,$c.R+$d)), [Math]::Max(0,[Math]::Min(255,$c.G+$d)), [Math]::Max(0,[Math]::Min(255,$c.B+$d))))
}
$g.Dispose(); $img.Dispose()
$bmp.Save($Out, [System.Drawing.Imaging.ImageFormat]::Png)
$bmp.Dispose()
"saved $Out"



