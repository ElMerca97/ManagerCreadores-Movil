# Texturas de los tres estadios de Uruguay (uruguay_gf.py): Estadio Centenario, Campeón del Siglo y Gran Parque Central.
# Letrero, letras pintadas en las butacas, trapos de la liga, bandera de Uruguay, la fachada de afuera de las tribunas
# (antes era hormigón liso y oscuro) y, en el Centenario, la Torre de los Homenajes. Los trapos, banderas y público de
# cada hinchada los pinta el juego.
#
#   powershell -ExecutionPolicy Bypass -File tools/blender/texturas_uruguay.ps1

$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
$root = Resolve-Path "$PSScriptRoot\..\.."

function Col($hex) { [System.Drawing.ColorTranslator]::FromHtml("#$hex") }
$WHITE = Col 'f4f4f4'; $CELESTE = Col '4aa8dc'; $NAVY = Col '13233f'; $SUN = Col 'f2c230'; $BLACK = Col '161616'
$YELLOW = Col 'f2c400'; $RED = Col 'c8202f'; $BLUE = Col '1d3f8f'

function New-Canvas($w, $h, $bg) {
  $bmp = New-Object System.Drawing.Bitmap $w, $h, ([System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
  $g = [System.Drawing.Graphics]::FromImage($bmp)
  $g.SmoothingMode = 'AntiAlias'; $g.InterpolationMode = 'HighQualityBicubic'; $g.TextRenderingHint = 'AntiAliasGridFit'
  $g.Clear($bg)
  return $bmp, $g
}
function Save($bmp, $g, $path) { $g.Dispose(); $bmp.Save($path, [System.Drawing.Imaging.ImageFormat]::Png); $bmp.Dispose() }
function Fill($g, $color, $x, $y, $w, $h) { $b = New-Object System.Drawing.SolidBrush $color; $g.FillRectangle($b, $x, $y, $w, $h); $b.Dispose() }
function Stretch($g, $text, $color, $x, $y, $w, $h) {
  $f = New-Object System.Drawing.Font 'Impact', 200, ([System.Drawing.FontStyle]::Regular), ([System.Drawing.GraphicsUnit]::Pixel)
  $path = New-Object System.Drawing.Drawing2D.GraphicsPath
  $path.AddString($text, $f.FontFamily, 0, 200, (New-Object System.Drawing.PointF 0, 0), [System.Drawing.StringFormat]::GenericTypographic)
  $r = $path.GetBounds()
  $m = New-Object System.Drawing.Drawing2D.Matrix
  $m.Translate($x, $y); $m.Scale($w / $r.Width, $h / $r.Height); $m.Translate(-$r.X, -$r.Y)
  $path.Transform($m)
  $b = New-Object System.Drawing.SolidBrush $color
  $g.FillPath($b, $path)
  $b.Dispose(); $path.Dispose(); $f.Dispose()
}
function Text($g, $text, $size, $color, $cx, $cy) {
  $f = New-Object System.Drawing.Font 'Impact', $size, ([System.Drawing.FontStyle]::Regular), ([System.Drawing.GraphicsUnit]::Pixel)
  $b = New-Object System.Drawing.SolidBrush $color
  $s = $g.MeasureString($text, $f)
  $g.DrawString($text, $f, $b, [float]($cx - $s.Width / 2), [float]($cy - $s.Height / 2))
  $f.Dispose(); $b.Dispose()
}
# Ruido suave para que las paredes no se vean planas (manchas de humedad, juntas).
function Grain($bmp, $amount, $seed) {
  $rng = New-Object System.Random $seed
  for ($y = 0; $y -lt $bmp.Height; $y += 2) {
    for ($x = 0; $x -lt $bmp.Width; $x += 2) {
      $c = $bmp.GetPixel($x, $y); $d = $rng.Next(-$amount, $amount + 1)
      $n = [System.Drawing.Color]::FromArgb($c.A, [Math]::Max(0, [Math]::Min(255, $c.R + $d)), [Math]::Max(0, [Math]::Min(255, $c.G + $d)), [Math]::Max(0, [Math]::Min(255, $c.B + $d)))
      $bmp.SetPixel($x, $y, $n); if ($x + 1 -lt $bmp.Width) { $bmp.SetPixel($x + 1, $y, $n) }
      if ($y + 1 -lt $bmp.Height) { $bmp.SetPixel($x, $y + 1, $n); if ($x + 1 -lt $bmp.Width) { $bmp.SetPixel($x + 1, $y + 1, $n) } }
    }
  }
}

# Bandera de Uruguay (512 x 340): nueve franjas y el Sol de Mayo en el cantón.
function Flag($path) {
  ($bmp, $g) = New-Canvas 512 340 $WHITE
  $h = 340 / 9
  for ($i = 1; $i -lt 9; $i += 2) { Fill $g (Col '0038a8') 0 ([int]($i * $h)) 512 ([int][Math]::Ceiling($h)) }
  Fill $g $WHITE 0 0 190 ([int]($h * 5))
  $b = New-Object System.Drawing.SolidBrush $SUN
  for ($k = 0; $k -lt 16; $k++) {
    $a = $k * [Math]::PI / 8; $cx = 95; $cy = 94
    $pts = @((New-Object System.Drawing.PointF ([float]($cx + [Math]::Cos($a) * 70)), ([float]($cy + [Math]::Sin($a) * 70))),
             (New-Object System.Drawing.PointF ([float]($cx + [Math]::Cos($a + 0.12) * 34)), ([float]($cy + [Math]::Sin($a + 0.12) * 34))),
             (New-Object System.Drawing.PointF ([float]($cx + [Math]::Cos($a - 0.12) * 34)), ([float]($cy + [Math]::Sin($a - 0.12) * 34))))
    $g.FillPolygon($b, $pts)
  }
  $g.FillEllipse($b, 95 - 34, 94 - 34, 68, 68)
  $b.Dispose()
  Save $bmp $g $path
}

# Fachada de afuera de las tribunas (512 x 512 = 4 x 4 m): pilar, paño de pared y una franja de aberturas.
function Exterior($path, $wall, $pillar, $band, $open, $seed) {
  ($bmp, $g) = New-Canvas 512 512 $wall
  Fill $g $pillar 0 0 72 512                                  # pilar de hormigón
  Fill $g ([System.Drawing.Color]::FromArgb(34, 0, 0, 0)) 72 0 10 512                        # su sombra
  Fill $g $band 72 40 440 26                                  # franja de color arriba
  Fill $g $open 150 150 290 150                               # abertura (ventilación / escalera)
  for ($x = 160; $x -lt 440; $x += 22) { Fill $g $pillar $x 150 6 150 }   # celosía
  Fill $g ([System.Drawing.Color]::FromArgb(48, 0, 0, 0)) 150 300 290 10
  for ($y = 340; $y -lt 512; $y += 56) { Fill $g ([System.Drawing.Color]::FromArgb(28, 0, 0, 0)) 72 $y 440 3 }  # juntas
  Grain $bmp 7 $seed
  Save $bmp $g $path
}

$specs = @(
  @{ dir = 'centenario'; sign = 'ESTADIO CENTENARIO'; year = '1930'; signBg = $NAVY; signFg = $WHITE; signLine = $CELESTE
     letras = @('URUGUAY', 'CENTENARIO'); letrasBg = $CELESTE; letrasFg = $WHITE
     trapos = @(@($CELESTE, $WHITE, 'LA CELESTE'), @($WHITE, $NAVY, 'CREADORES'))
     ext = @('c4beb0', 'aea898', $CELESTE, '3a3f45') },
  @{ dir = 'campeonsiglo'; sign = "CAMPE$([char]0x00D3)N DEL SIGLO"; year = '2016'; signBg = $BLACK; signFg = $YELLOW; signLine = $YELLOW
     letras = @('MONTEVIDEO', "CAMPE$([char]0x00D3)N DEL SIGLO"); letrasBg = $BLACK; letrasFg = $YELLOW
     trapos = @(@($YELLOW, $BLACK, 'VAMOS'), @($BLACK, $YELLOW, 'CREADORES'))
     ext = @('8d8f93', '6d7075', $YELLOW, '1e2023') },
  @{ dir = 'parquecentral'; sign = 'GRAN PARQUE CENTRAL'; year = '1900'; signBg = $WHITE; signFg = $BLUE; signLine = $RED
     letras = @('LA BLANQUEADA', 'PARQUE CENTRAL'); letrasBg = $WHITE; letrasFg = $BLUE
     trapos = @(@($WHITE, $BLUE, 'LA BLANQUEADA'), @($BLUE, $WHITE, 'CREADORES'))
     ext = @('d8d6cf', 'bdbab1', $RED, '2a2e3a') }
)

foreach ($s in $specs) {
  $out = "$root\data\media\objects\stadiums\$($s.dir)"
  New-Item -ItemType Directory -Force $out | Out-Null

  # letrero de la tribuna principal (2048 x 160)
  ($bmp, $g) = New-Canvas 2048 160 $s.signBg
  Fill $g $s.signLine 0 0 2048 8; Fill $g $s.signLine 0 152 2048 8
  Text $g $s.sign 104 $s.signFg 1024 80
  Text $g $s.year 60 $s.signLine 1900 80
  Text $g $s.year 60 $s.signLine 148 80
  Save $bmp $g "$out\letrero.png"

  # letras pintadas sobre las butacas (2048 x 256): las altas y angostas de las tribunas uruguayas
  for ($i = 0; $i -lt 2; $i++) {
    ($bmp, $g) = New-Canvas 2048 256 $s.letrasBg
    Stretch $g $s.letras[$i] $s.letrasFg 10 12 2028 232
    Save $bmp $g "$out\letras_$i.png"
  }

  # trapos de la liga (512 x 256)
  for ($i = 0; $i -lt 2; $i++) {
    $t = $s.trapos[$i]
    ($bmp, $g) = New-Canvas 512 256 $t[0]
    Fill $g $t[1] 0 0 512 18; Fill $g $t[1] 0 238 512 18
    Text $g $t[2] 104 $t[1] 256 128
    Save $bmp $g "$out\trapo_$i.png"
  }

  Flag "$out\bandera.png"
  $e = $s.ext
  Exterior "$out\exterior.png" (Col $e[0]) (Col $e[1]) $e[2] (Col $e[3]) ($s.dir.Length * 7)
  foreach ($f in 'fachada_blanca', 'fachada_beige', 'fachada_gris', 'fachada_vidrio') {
    Copy-Item "$root\data\media\objects\stadiums\bombonera\$f.png" "$out\$f.png" -Force
  }
}

# Fachadas de afuera de los estadios que ya estaban (antes muro liso oscuro): El Faro, La Estación y La Torre
Exterior "$root\data\media\objects\stadiums\bombonera\exterior.png" (Col 'bfbab0') (Col 'a8a397') (Col 'f2c400') (Col '22304f') 11
Exterior "$root\data\media\objects\stadiums\siglo\exterior.png" (Col 'a9aaad') (Col '8b8d91') (Col '7a2230') (Col '1e2023') 12
Exterior "$root\data\media\objects\stadiums\torre\exterior.png" (Col 'c6c1b4') (Col 'aea99c') $CELESTE (Col '3a3f45') 13

# Torre de los Homenajes (256 x 512 = 4 x 8 m): hormigón blanco con las aletas verticales y una franja por piso.
($bmp, $g) = New-Canvas 256 512 (Col 'ece9e1')
for ($x = 8; $x -lt 256; $x += 42) { Fill $g (Col 'cfcac0') $x 0 12 512; Fill $g (Col 'b9b4a9') ($x + 12) 0 4 512 }
Fill $g (Col '9c978d') 0 0 256 10
Fill $g (Col '3c4048') 60 300 136 120
Grain $bmp 5 77
Save $bmp $g "$root\data\media\objects\stadiums\centenario\torre.png"

Write-Output "Texturas de los estadios de Uruguay listas"
