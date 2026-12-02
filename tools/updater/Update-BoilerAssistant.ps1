# Boiler Assistant USB updater (Windows) - Homesteader Controls.
# Adapted from Karl's original updater. Started by Update-BoilerAssistant.cmd.
#
# Downloads the current release from the Homesteader update service (the same
# firmware-releases folder the controllers' own OTA update uses), checks its
# SHA-256, and uploads it to a UNO R4 WiFi over USB with the bundled
# arduino-cli. Without internet it falls back to the firmware in .\firmware.
#
#   -Port COM5   skip board detection and use this port
#   -DryRun      do everything except the upload (for testing and support)
#   -NoPrompt    never wait for the keyboard (fail instead of asking)
param(
    [string]$Port,
    [switch]$DryRun,
    [switch]$NoPrompt
)

$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'   # much faster Invoke-WebRequest
$root = Split-Path -Parent $MyInvocation.MyCommand.Path
$cli = Join-Path $root 'tools\arduino-cli.exe'
$cliData = Join-Path $root 'tools\arduino-data'
$cliConfig = Join-Path $root 'tools\arduino-cli.yaml'
$firmwareDir = Join-Path $root 'firmware'
$fqbn = 'arduino:renesas_uno:unor4wifi'
$releaseBase = 'https://raw.githubusercontent.com/Homesteader-Controls/Boiler-Assistant/main/firmware-releases'
$headers = @{ 'User-Agent' = 'BoilerAssistant-Updater' }

if (-not (Test-Path $cli)) { throw "The bundled Arduino CLI is missing: $cli" }
if (-not (Test-Path $cliData)) { throw "The bundled Arduino CLI data is missing: $cliData" }

@"
directories:
  data: $($cliData -replace '\\', '/')
  downloads: $($cliData -replace '\\', '/')/staging
  user: $($root -replace '\\', '/')/sketches
"@ | Set-Content -Path $cliConfig -Encoding ascii

function Get-Sha256([string]$path) {
    (Get-FileHash -Path $path -Algorithm SHA256).Hash.ToLowerInvariant()
}

# The expected hash is the first word of a "<hash>  <name>" .sha256 file.
function Read-ExpectedHash([string]$text) {
    ($text.Trim() -split '\s+')[0].ToLowerInvariant()
}

function Get-ReleaseFromService {
    Write-Host 'Checking the Homesteader update service for the current release...' -ForegroundColor Yellow
    try {
        $version = (Invoke-WebRequest -Uri "$releaseBase/version.txt" -Headers $headers -TimeoutSec 15 -UseBasicParsing).Content.Trim()
    } catch {
        Write-Host "Could not reach the update service: $($_.Exception.Message)" -ForegroundColor DarkYellow
        return $null
    }
    if ($version -notmatch '^\d+\.\d+\.\d+$') {
        Write-Host "The update service returned an unexpected version: '$version'" -ForegroundColor DarkYellow
        return $null
    }

    $name = "BoilerAssistant_$version.bin"
    $destination = Join-Path $firmwareDir $name
    $partial = "$destination.download"
    try {
        $expected = Read-ExpectedHash (Invoke-WebRequest -Uri "$releaseBase/$name.sha256" -Headers $headers -TimeoutSec 15 -UseBasicParsing).Content
        Write-Host "Downloading $name ..." -ForegroundColor Yellow
        Invoke-WebRequest -Uri "$releaseBase/$name" -OutFile $partial -Headers $headers -TimeoutSec 120 -UseBasicParsing
    } catch {
        Remove-Item $partial -ErrorAction SilentlyContinue
        Write-Host "Could not download release $version`: $($_.Exception.Message)" -ForegroundColor DarkYellow
        return $null
    }
    if ((Get-Sha256 $partial) -ne $expected) {
        Remove-Item $partial
        Write-Host "The download of $name failed its SHA-256 check and was discarded." -ForegroundColor Red
        return $null
    }
    Move-Item -Force $partial $destination
    Set-Content -Path "$destination.sha256" -Value "$expected  $name" -Encoding ascii
    return [pscustomobject]@{ Version = $version; Path = $destination }
}

# Newest bundled firmware whose .sha256 matches, compared as version numbers.
function Get-BundledRelease {
    $candidates = foreach ($file in Get-ChildItem $firmwareDir -Filter 'BoilerAssistant_*.bin' -ErrorAction SilentlyContinue) {
        if ($file.Name -notmatch '^BoilerAssistant_(\d+\.\d+\.\d+)\.bin$') { continue }
        $version = $Matches[1]
        $hashFile = "$($file.FullName).sha256"
        if (-not (Test-Path $hashFile)) { continue }
        if ((Get-Sha256 $file.FullName) -ne (Read-ExpectedHash (Get-Content $hashFile -Raw))) {
            Write-Host "Skipping $($file.Name): it does not match its SHA-256 file." -ForegroundColor DarkYellow
            continue
        }
        [pscustomobject]@{ Version = $version; Path = $file.FullName; Sort = [version]$version }
    }
    $candidates | Sort-Object Sort -Descending | Select-Object -First 1
}

Write-Host ''
Write-Host 'Boiler Assistant updater - Homesteader Controls' -ForegroundColor Cyan
if (-not $NoPrompt) {
    Write-Host 'Connect the UNO R4 WiFi with a USB cable.'
    Write-Host 'Close Arduino IDE and any serial monitor, then press Enter.'
    Read-Host | Out-Null
}

if (-not (Test-Path $firmwareDir)) { New-Item -ItemType Directory -Path $firmwareDir | Out-Null }

$release = Get-ReleaseFromService
if (-not $release) {
    Write-Host 'Using the firmware bundled in this updater instead.' -ForegroundColor DarkYellow
    $release = Get-BundledRelease
}
if (-not $release) { throw 'No verified firmware is available, online or bundled.' }
Write-Host "Firmware: version $($release.Version) ($($release.Path))" -ForegroundColor Cyan

if (-not $Port) {
    $listing = & $cli --config-file $cliConfig board list --format json 2>$null | Out-String
    $detected = if ($listing.Trim()) { ($listing | ConvertFrom-Json).detected_ports } else { @() }
    $match = $detected | Where-Object {
        $_.matching_boards -and ($_.matching_boards | Where-Object { $_.fqbn -eq $fqbn })
    } | Select-Object -First 1
    if ($match) { $Port = $match.port.address; Write-Host "Found the UNO R4 WiFi on $Port." }
}
if (-not $Port -and -not $NoPrompt -and -not $DryRun) {
    $Port = Read-Host 'Board not detected automatically. Enter the COM port, for example COM5'
}
if (-not $Port -and -not $DryRun) { throw 'No serial port was found or entered.' }

if ($DryRun) {
    Write-Host "Dry run: would upload version $($release.Version) to $(if ($Port) { $Port } else { '(no board found)' })." -ForegroundColor Green
    exit 0
}

# The UNO R4 WiFi sometimes misses the automatic switch into upload mode
# ("No device found"), so retry once; after that, have the user put the board
# into upload mode by hand. A failed upload leaves the board blank but
# undamaged: its bootloader is protected, and the next good upload restores it.
function Invoke-Upload {
    & $cli --config-file $cliConfig upload --fqbn $fqbn --port $Port --input-file $release.Path | Out-Host
    return $LASTEXITCODE
}

Write-Host "Uploading Boiler Assistant $($release.Version) to $Port ..." -ForegroundColor Yellow
$code = Invoke-Upload
if ($code -ne 0) {
    Write-Host 'The board did not answer. Trying again in 5 seconds...' -ForegroundColor DarkYellow
    Start-Sleep -Seconds 5
    $code = Invoke-Upload
}
while ($code -ne 0 -and -not $NoPrompt) {
    Write-Host ''
    Write-Host 'The upload did not complete. Put the board into upload mode by hand:' -ForegroundColor Red
    Write-Host '  1. Unplug the USB cable, wait 5 seconds, and plug it back in.'
    Write-Host '  2. Press the RESET button twice quickly. The orange L LED fades in and out.'
    Write-Host 'Then press Enter to try again, or close this window to stop.'
    Read-Host | Out-Null
    $code = Invoke-Upload
}
if ($code -ne 0) { throw "Upload failed with exit code $code." }

Write-Host ''
Write-Host 'Update completed successfully.' -ForegroundColor Green
Write-Host 'The controller restarts with the new firmware.'
exit 0
