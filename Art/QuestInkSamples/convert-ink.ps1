param(
    [Parameter(Mandatory=$true)][string]$InputImage,
    [Parameter(Mandatory=$true)][string]$OutputImage
)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
$source = [System.Drawing.Bitmap]::new($InputImage)
$result = [System.Drawing.Bitmap]::new($source.Width, $source.Height, [System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
$transparent = 0
$partial = 0
$strong = 0
$maxAlpha = 0
try {
    for ($y=0; $y -lt $source.Height; $y++) {
        for ($x=0; $x -lt $source.Width; $x++) {
            $pixel = $source.GetPixel($x,$y)
            $brightness = (0.2126*$pixel.R + 0.7152*$pixel.G + 0.0722*$pixel.B)/255.0
            # Ignore near-white encoding noise, preserve continuous midtone density.
            $density = [Math]::Clamp((1.0-$brightness-0.025)/0.80, 0.0, 1.0)
            $alpha = [int][Math]::Round(255*0.94*[Math]::Pow($density,0.92)*$pixel.A/255.0)
            # Light, translucent warm brown through dark umber, straight alpha.
            $red = [int][Math]::Round(119-77*$density)
            $green = [int][Math]::Round(83-57*$density)
            $blue = [int][Math]::Round(46-32*$density)
            # Keep brown RGB beneath alpha=0 to avoid white fringes in filtering.
            $result.SetPixel($x,$y,[System.Drawing.Color]::FromArgb($alpha,$red,$green,$blue))
            if ($alpha -eq 0) {$transparent++} elseif ($alpha -lt 192) {$partial++} else {$strong++}
            $maxAlpha = [Math]::Max($maxAlpha,$alpha)
        }
    }
    $result.Save($OutputImage,[System.Drawing.Imaging.ImageFormat]::Png)
    [pscustomobject]@{Width=$result.Width;Height=$result.Height;TransparentPixels=$transparent;PartialPixels=$partial;StrongInkPixels=$strong;MaximumAlpha=$maxAlpha;Output=$OutputImage} | ConvertTo-Json
}
finally {
    $source.Dispose()
    $result.Dispose()
}
