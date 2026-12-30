# Draws the YouTube artwork for the FrontTube app and a Jellyfin icon in the size of the stock tiles.
# Usage: make_art.ps1 -Fonts <folder with Roboto-Bold.ttf> -JellyfinIcon <JellyfinTV's 640x360 AppIcon.png> -Out <folder>
param([Parameter(Mandatory)]$Fonts, [Parameter(Mandatory)]$JellyfinIcon, [Parameter(Mandatory)]$Out)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
$png = [Drawing.Imaging.ImageFormat]::Png
$pf = New-Object Drawing.Text.PrivateFontCollection; $pf.AddFontFile((Resolve-Path "$Fonts\Roboto-Bold.ttf").Path)
$roboto = $pf.Families[0]
New-Item -ItemType Directory -Force $Out | Out-Null
$Out = (Resolve-Path $Out).Path

function New-Canvas([int]$w, [int]$h) {
    $b = New-Object Drawing.Bitmap $w, $h, ([Drawing.Imaging.PixelFormat]::Format32bppArgb)
    $g = [Drawing.Graphics]::FromImage($b)
    $g.SmoothingMode = 'AntiAlias'; $g.PixelOffsetMode = 'HighQuality'; $g.InterpolationMode = 'HighQualityBicubic'
    $b, $g
}
function New-Round([float]$x, [float]$y, [float]$w, [float]$h, [float]$r) {
    $p = New-Object Drawing.Drawing2D.GraphicsPath; $d = 2 * $r
    $p.AddArc($x, $y, $d, $d, 180, 90); $p.AddArc($x + $w - $d, $y, $d, $d, 270, 90)
    $p.AddArc($x + $w - $d, $y + $h - $d, $d, $d, 0, 90); $p.AddArc($x, $y + $h - $d, $d, $d, 90, 90); $p.CloseFigure()
    , $p
}
$white = [Drawing.Brushes]::White
$red = New-Object Drawing.SolidBrush ([Drawing.Color]::FromArgb(255, 0, 0))

# The play button, $h high and 1.42 $h wide. $mono: white with the triangle cut out.
function Draw-Mark($g, [float]$x, [float]$y, [float]$h, [switch]$mono) {
    $w = 1.42 * $h; $cx = $x + $w / 2; $cy = $y + $h / 2; $t = 0.215 * $h
    $card = New-Round $x $y $w $h (0.23 * $h)
    $tri = [Drawing.PointF[]]@((New-Object Drawing.PointF ($cx - 0.78 * $t), ($cy - $t)),
        (New-Object Drawing.PointF ($cx + 0.96 * $t), $cy), (New-Object Drawing.PointF ($cx - 0.78 * $t), ($cy + $t)))
    if ($mono) { $card.FillMode = 'Alternate'; $card.AddPolygon($tri); $g.FillPath($white, $card); return }
    $g.FillPath($red, $card); $g.FillPolygon($white, $tri)
}

# Button and name side by side, centred.
function Draw-Logo($g, [float]$w, [float]$h, [float]$mark, $brush, [switch]$mono) {
    $p = New-Object Drawing.Drawing2D.GraphicsPath
    $p.AddString('YouTube', $roboto, [int][Drawing.FontStyle]::Bold, (1.08 * $mark), (New-Object Drawing.PointF 0, 0), [Drawing.StringFormat]::GenericTypographic)
    $m = New-Object Drawing.Drawing2D.Matrix; $m.Scale(0.86, 1); $p.Transform($m)
    $b = $p.GetBounds(); $gap = 0.2 * $mark; $x = ($w - 1.42 * $mark - $gap - $b.Width) / 2
    Draw-Mark $g $x (($h - $mark) / 2) $mark -mono:$mono
    $m = New-Object Drawing.Drawing2D.Matrix; $m.Translate($x + 1.42 * $mark + $gap - $b.X, $h / 2 - $b.Y - $b.Height / 2); $p.Transform($m)
    $g.FillPath($brush, $p)
}

$b, $g = New-Canvas 400 400; $g.Clear([Drawing.Color]::White); Draw-Mark $g 58 100 200; $g.Dispose(); $b.Save("$Out\icon.png", $png)
$b, $g = New-Canvas 1984 444; Draw-Logo $g 1984 444 290 $white; $g.Dispose(); $b.Save("$Out\splash.png", $png)
$b, $g = New-Canvas 480 96; Draw-Logo $g 480 96 70 $white -mono; $g.Dispose(); $b.Save("$Out\logo.png", $png)

# The home screen tile: white, with the stock tiles' size and corner radius (14 at 1080).
$dark = New-Object Drawing.SolidBrush ([Drawing.Color]::FromArgb(40, 40, 40))
foreach ($s in @(@(282, 159, 1080), @(188, 106, 720))) {
    $k = $s[0] / 282; $b, $g = New-Canvas $s[0] $s[1]
    $g.FillPath($white, (New-Round 0 0 $s[0] $s[1] (14 * $k))); Draw-Logo $g $s[0] $s[1] (48 * $k) $dark; $g.Dispose()
    $b.Save("$Out\tile@$($s[2]).png", $png)
}

# Jellyfin: the app's own picture, whole, scaled to the size of the icons Apple's server sends, with their corners.
$src = [Drawing.Image]::FromFile((Resolve-Path $JellyfinIcon).Path)
foreach ($s in @(@(284, 161, 1080), @(190, 108, 720))) {
    $k = $s[0] / 284; $w = $s[0] - 2; $h = $s[1] - 2
    $pic, $g = New-Canvas $s[0] $s[1]
    $f = [Math]::Max($w / $src.Width, $h / $src.Height); $dw = $src.Width * $f; $dh = $src.Height * $f
    $g.DrawImage($src, [float](($s[0] - $dw) / 2), [float](($s[1] - $dh) / 2), [float]$dw, [float]$dh); $g.Dispose()
    $b, $g = New-Canvas $s[0] $s[1]
    $g.FillPath((New-Object Drawing.TextureBrush $pic), (New-Round 1 1 $w $h (14 * $k))); $g.Dispose()
    $b.Save("$Out\jellyfin@$($s[2]).png", $png)
}
$src.Dispose()
