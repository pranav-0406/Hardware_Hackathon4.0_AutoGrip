param(
  [Parameter(Mandatory)][ValidatePattern('^COM[0-9]+$')][string]$Port,
  [Parameter(Mandatory)][ValidateSet('terminal_block','solder_spool','empty')][string]$Label,
  [ValidateSet('trial','train','test')][string]$Split='trial'
)
$ErrorActionPreference='Stop'
$folder=Join-Path $PSScriptRoot "..\data\$Split\$Label"
New-Item -ItemType Directory -Force -Path $folder | Out-Null
$link=New-Object System.IO.Ports.SerialPort($Port,115200)
$link.ReadTimeout=10000
try {
  $link.Open()
  Start-Sleep -Seconds 3
  Write-Host $link.ReadExisting()
  while ((Read-Host 'Reposition part. Enter to take a photo, q to quit') -ne 'q') {
    $link.WriteLine('SNAP')
    do {
      $header=$link.ReadLine().Trim()
      if ($header -like 'ERR*') {throw $header}
    } until ($header -match '^JPEG ([0-9]+)$')
    $size=[int]$Matches[1]
    if ($size -lt 4 -or $size -gt 500000) {throw 'Bad frame length'}
    $frame=New-Object byte[] $size
    $pos=0
    while ($pos -lt $size) {
      $pos+=$link.Read($frame,$pos,($size-$pos))
    }
    if ($frame.Length -lt 1000) {throw 'Frame too small'}
    if ($frame[0] -ne 255 -or $frame[1] -ne 216 -or $frame[-2] -ne 255 -or $frame[-1] -ne 217) {throw 'Incomplete JPEG'}
    $dest=Join-Path $folder "$Label.$(Get-Date -Format yyyyMMdd-HHmmss-fff).jpg"
    [IO.File]::WriteAllBytes($dest,$frame)
    Write-Host $dest
  }
} finally { $link.Dispose() }
