# Texturas de los estadios reales (estadios_gf.py): Centenario, Campeón del Siglo y Gran Parque Central, y Maracaná,
# Wembley, San Siro, Múnich y Azteca. Los textos con tildes van con [char] (PowerShell 5 lee este archivo como ANSI).
# Letrero, letras pintadas en las butacas, trapos de la liga, bandera del país, la fachada de afuera de las tribunas
# (antes era hormigón liso y oscuro) y, en el Centenario, la Torre de los Homenajes. Los trapos, banderas y público de
# cada hinchada los pinta el juego.
#
#   powershell -ExecutionPolicy Bypass -File tools/blender/texturas_estadios.ps1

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

# Banderas de los países de los estadios del mundo (sin escudos detallados: a la distancia de la cancha no se leen).
function Tricolor($path, $c1, $c2, $c3, $vertical, $h) {
  ($bmp, $g) = New-Canvas 512 $h (Col $c2)
  if ($vertical) { Fill $g (Col $c1) 0 0 171 $h; Fill $g (Col $c3) 341 0 171 $h }
  else { $t = [int]($h / 3); Fill $g (Col $c1) 0 0 512 $t; Fill $g (Col $c3) 0 ($h - $t) 512 $t }
  return $bmp, $g
}
function NationalFlag($kind, $path) {
  switch ($kind) {
    'uruguay' { Flag $path }
    'brasil' {
      ($bmp, $g) = New-Canvas 512 358 (Col '009c3b')
      $b = New-Object System.Drawing.SolidBrush (Col 'ffdf00')
      $g.FillPolygon($b, [System.Drawing.PointF[]]@((New-Object System.Drawing.PointF 44, 179), (New-Object System.Drawing.PointF 256, 31),
                                                    (New-Object System.Drawing.PointF 468, 179), (New-Object System.Drawing.PointF 256, 327)))
      $b.Color = Col '002776'; $g.FillEllipse($b, 166, 89, 180, 180)
      $p = New-Object System.Drawing.Pen $WHITE, 12
      $g.SetClip((New-Object System.Drawing.RectangleF 166, 89, 180, 180)); $g.DrawArc($p, 120, 150, 280, 220, 200, 140); $g.ResetClip()
      $b.Color = $WHITE
      foreach ($s in @(@(210, 200), @(240, 225), @(280, 215), @(300, 240), @(255, 250), @(225, 245))) { $g.FillEllipse($b, $s[0], $s[1], 6, 6) }
      $b.Dispose(); $p.Dispose()
      Save $bmp $g $path
    }
    'inglaterra' {
      ($bmp, $g) = New-Canvas 512 307 $WHITE
      Fill $g (Col 'ce1124') 0 123 512 61; Fill $g (Col 'ce1124') 225 0 61 307
      Save $bmp $g $path
    }
    'italia' { ($bmp, $g) = Tricolor $path '009246' 'f1f2f1' 'ce2b37' $true 341; Save $bmp $g $path }
    'alemania' { ($bmp, $g) = Tricolor $path '000000' 'dd0000' 'ffce00' $false 307; Save $bmp $g $path }
    'mexico' {
      ($bmp, $g) = Tricolor $path '006847' 'ffffff' 'ce1126' $true 292
      $b = New-Object System.Drawing.SolidBrush (Col '8b5a2b'); $g.FillEllipse($b, 226, 106, 60, 72)
      $p = New-Object System.Drawing.Pen (Col '3c8a3e'), 7; $g.DrawArc($p, 210, 110, 92, 90, 20, 140)
      $b.Dispose(); $p.Dispose()
      Save $bmp $g $path
    }
  }
}

# Rampas de San Siro (512 x 512 = 4 x 4 m): hormigón con las rampas que suben en diagonal suave; el dibujo se repite
# justo en el borde, así en las torres la espiral da la vuelta sin cortes.
function Ramps($path, $seed) {
  ($bmp, $g) = New-Canvas 512 512 (Col 'b9b4a9')
  $dark = New-Object System.Drawing.SolidBrush (Col '6f6b63'); $rail = New-Object System.Drawing.SolidBrush (Col 'e2dfd7')
  for ($c = -256; $c -le 2048; $c += 256) {
    $g.FillPolygon($dark, [System.Drawing.PointF[]]@((New-Object System.Drawing.PointF $c, 0), (New-Object System.Drawing.PointF ($c + 70), 0),
                                                     (New-Object System.Drawing.PointF ($c + 70 - 1024), 512), (New-Object System.Drawing.PointF ($c - 1024), 512)))
    $g.FillPolygon($rail, [System.Drawing.PointF[]]@((New-Object System.Drawing.PointF ($c + 70), 0), (New-Object System.Drawing.PointF ($c + 82), 0),
                                                     (New-Object System.Drawing.PointF ($c + 82 - 1024), 512), (New-Object System.Drawing.PointF ($c + 70 - 1024), 512)))
  }
  $dark.Dispose(); $rail.Dispose()
  Grain $bmp 7 $seed
  Save $bmp $g $path
}

# Columnata de hormigón con las galerías abiertas detrás (Maracaná, Azteca), 512 x 512 = 4 x 4 m: el pilar, la losa de
# cada piso y la sombra de la galería; en un cerramiento alto se lee como las rampas y pasillos de afuera del estadio.
function Galleries($path, $concrete, $shade, $band, $seed) {
  ($bmp, $g) = New-Canvas 512 512 (Col $shade)
  Fill $g (Col '24272b') 150 150 362 250                                   # fondo de la galería (en sombra)
  for ($x = 170; $x -lt 512; $x += 64) { Fill $g (Col '3a3e44') $x 170 6 230 }   # baranda
  Fill $g (Col $concrete) 0 0 150 512                                      # pilar
  Fill $g ([System.Drawing.Color]::FromArgb(40, 0, 0, 0)) 150 0 14 512
  Fill $g (Col $concrete) 0 400 512 112                                    # losa del piso
  Fill $g (Col $band) 0 400 512 10
  Fill $g (Col $concrete) 0 0 512 150
  Grain $bmp 6 $seed
  Save $bmp $g $path
}

# Revestimiento de paneles plateados con una franja de vidrio (Wembley), 512 x 512 = 4 x 4 m.
function Cladding($path, $seed) {
  ($bmp, $g) = New-Canvas 512 512 (Col 'cdd1d5')
  for ($y = 0; $y -lt 512; $y += 64) { Fill $g (Col '8f959b') 0 $y 512 3 }
  for ($x = 0; $x -lt 512; $x += 128) { Fill $g (Col '9da3a9') $x 0 3 512 }
  Fill $g (Col '3a4c5e') 0 320 512 80                                      # vidrio
  for ($x = 0; $x -lt 512; $x += 64) { Fill $g (Col '7c838a') $x 320 4 80 }
  Fill $g (Col 'c4122f') 0 400 512 6
  Grain $bmp 5 $seed
  Save $bmp $g $path
}

# Piel de Múnich (512 x 512 = 4 x 4 m): almohadones de rombo, blancos, con la costura y un brillo en el medio.
function Cushions($path) {
  ($bmp, $g) = New-Canvas 512 512 (Col 'e6eaee')
  $hi = New-Object System.Drawing.SolidBrush (Col 'f7f9fb')
  foreach ($c in @(@(256, 256), @(0, 0), @(512, 0), @(0, 512), @(512, 512))) { $g.FillEllipse($hi, $c[0] - 130, $c[1] - 110, 260, 220) }
  $hi.Dispose()
  $p = New-Object System.Drawing.Pen (Col '9aa3ab'), 7
  $g.DrawLine($p, 0, 256, 256, 0); $g.DrawLine($p, 256, 0, 512, 256); $g.DrawLine($p, 512, 256, 256, 512); $g.DrawLine($p, 256, 512, 0, 256)
  $p.Dispose()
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
     ext = @('d8d6cf', 'bdbab1', $RED, '2a2e3a') },
  # los del mundo: sin letras pintadas en las butacas
  @{ dir = 'maracana'; sign = "EST$([char]0x00C1)DIO DO MARACAN$([char]0x00C3)"; year = '1950'; signBg = (Col '0d5a36'); signFg = $WHITE; signLine = $YELLOW
     flag = 'brasil'; trapos = @(@($YELLOW, (Col '0d5a36'), 'VAMOS'), @((Col '1f5fae'), $WHITE, 'CREADORES'))
     ext = @('dcd9d1', 'c9c4b8', (Col '0d5a36'), '3a3f45') },
  @{ dir = 'wembley'; sign = 'WEMBLEY STADIUM'; year = '2007'; signBg = (Col '1b1f2a'); signFg = $WHITE; signLine = (Col 'c4122f')
     flag = 'inglaterra'; trapos = @(@($WHITE, (Col 'c4122f'), 'VAMOS'), @((Col 'c4122f'), $WHITE, 'CREADORES'))
     ext = @('a7adb3', '8c9298', (Col 'c4122f'), '2a3a48') },
  @{ dir = 'sansiro'; sign = 'STADIO SAN SIRO'; year = '1926'; signBg = (Col '2a2e3a'); signFg = $WHITE; signLine = $RED
     flag = 'italia'; trapos = @(@($RED, $WHITE, 'VAMOS'), @($BLUE, $WHITE, 'CREADORES')); ramps = $true },
  @{ dir = 'munich'; sign = "FUSSBALL ARENA M$([char]0x00DC)NCHEN"; year = '2005'; signBg = (Col '1d1f22'); signFg = $WHITE; signLine = (Col 'dc052d')
     flag = 'alemania'; trapos = @(@($WHITE, (Col 'dc052d'), 'VAMOS'), @((Col 'dc052d'), $WHITE, 'CREADORES'))
     ext = @('9aa0a6', '80868c', (Col 'dc052d'), '2a2e33') },
  @{ dir = 'azteca'; sign = 'ESTADIO AZTECA'; year = '1966'; signBg = (Col '1b7a43'); signFg = $WHITE; signLine = $WHITE
     flag = 'mexico'; trapos = @(@((Col '1b7a43'), $WHITE, 'VAMOS'), @($WHITE, (Col '1b7a43'), 'CREADORES'))
     ext = @('bdb7aa', 'a39d90', (Col '1b7a43'), '2e3238') }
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
  for ($i = 0; $s.letras -and $i -lt 2; $i++) {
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

  NationalFlag $(if ($s.flag) { $s.flag } else { 'uruguay' }) "$out\bandera.png"
  if ($s.ramps) {
    Ramps "$out\exterior.png" 21; Ramps "$out\espiral.png" 22
  } elseif ($s.dir -eq 'maracana') { Galleries "$out\exterior.png" 'd9d6ce' 'c4c0b6' '0d5a36' 23
  } elseif ($s.dir -eq 'azteca') { Galleries "$out\exterior.png" 'bdb7aa' 'a8a295' '1b7a43' 24
  } elseif ($s.dir -eq 'wembley') { Cladding "$out\exterior.png" 25
  } else {
    $e = $s.ext
    Exterior "$out\exterior.png" (Col $e[0]) (Col $e[1]) $e[2] (Col $e[3]) ($s.dir.Length * 7)
  }
  if ($s.dir -eq 'munich') { Cushions "$out\piel.png" }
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

Write-Output "Texturas de los estadios listas"
