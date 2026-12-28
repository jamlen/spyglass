# Builds the label panel with the MSFS 2024 SDK's package tool and puts it in the Community folder.
# -Remove takes it out again. -Steam picks the Steam copy when both it and the Store copy are installed.
param([switch]$Remove, [switch]$Steam, [string]$Sdk,
    [string]$Logos = "$env:LOCALAPPDATA\Spyglass\logos")
$ErrorActionPreference = 'Stop'
$name = 'spyglass-label'

$configs = @(
    @{ Steam = $false; File = "$env:LOCALAPPDATA\Packages\Microsoft.Limitless_8wekyb3d8bbwe\LocalCache\UserCfg.opt" },
    @{ Steam = $true; File = "$env:APPDATA\Microsoft Flight Simulator 2024\UserCfg.opt" }
) | Where-Object { Test-Path $_.File }
if ($Steam) { $configs = $configs | Where-Object { $_.Steam } }
$config = $configs | Select-Object -First 1
if (-not $config) { throw "Can't find MSFS 2024's UserCfg.opt, so can't tell where its Community folder is." }
$line = Select-String -Path $config.File -Pattern '^\s*InstalledPackagesPath\s+"(.+)"' | Select-Object -First 1
if (-not $line) { throw "No InstalledPackagesPath in $($config.File)." }
$community = Join-Path $line.Matches[0].Groups[1].Value 'Community'
if (-not (Test-Path $community)) { throw "No Community folder at $community." }
$installed = Join-Path $community $name

if (Get-Process -Name 'FlightSimulator2024' -ErrorAction SilentlyContinue) {
    throw 'Close MSFS 2024 first: it only looks for new panels when it starts, and the package tool needs it closed.'
}
if ($Remove) {
    if (Test-Path $installed) { Remove-Item -Recurse -Force $installed }
    Write-Host "Removed $installed"
    return
}

$tool = @($Sdk, $env:MSFS2024_SDK, 'C:\MSFS 2024 SDK') | Where-Object { $_ } |
    ForEach-Object { Join-Path $_ 'Tools\bin\fspackagetool.exe' } | Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $tool) { throw "Can't find the MSFS 2024 SDK. Run: install.cmd -Sdk `"<its folder>`"" }

$project = Join-Path $PSScriptRoot 'project'
$definition = "$project\PackageDefinitions\$name.xml"
$options = @("`"$project\$name.xml`"", '-nopause')
if ($config.Steam) { $options += '-forcesteam' }

# The built package's folder, once the tool has written all of it.
function Find-Built {
    $layout = Get-ChildItem -Path "$project\Packages" -Recurse -Filter 'layout.json' -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($layout -and (Test-Path (Join-Path $layout.DirectoryName 'manifest.json')) -and
        (Get-ChildItem -Path $layout.DirectoryName -Recurse -Filter '*.spb')) { return $layout.DirectoryName }
}

# The airline logos go in the package, as a panel can't read files outside it.
$html = "$project\PackageSources\html_ui\InGamePanels\SpyglassLabel"
if (Test-Path "$html\logos") { Remove-Item -Recurse -Force "$html\logos" }
if (Test-Path $Logos) {
    New-Item -ItemType Directory "$html\logos" | Out-Null
    Copy-Item "$Logos\*.png" "$html\logos"
    Write-Host "Logos: $(@(Get-ChildItem "$html\logos").Count) from $Logos"
} else {
    Write-Host "No logos at $Logos, so the label will show the airlines' names."
}

# MSFS refuses a package whose order hint it doesn't like, and the documentation names none for toolbar
# panels, so each likely one is tried.
$built = $null
foreach ($hint in 'UI_PATCH', 'PANEL_PATCH', 'CUSTOM_INSTRUMENT') {
    foreach ($old in 'Packages', 'PackagesMetadata', '_PackageInt') {
        $path = Join-Path $project $old
        if (Test-Path $path) { Remove-Item -Recurse -Force $path }
    }
    $xml = [IO.File]::ReadAllText($definition) -replace '<PackageOrderHint>.*?</PackageOrderHint>', "<PackageOrderHint>$hint</PackageOrderHint>"
    [IO.File]::WriteAllText($definition, $xml)
    Write-Host "Building the panel as $hint. The package tool starts MSFS in the background; this can take a few minutes."
    Start-Process -FilePath $tool -ArgumentList $options -WorkingDirectory $project -Wait -NoNewWindow

    # The tool can return before MSFS has finished: wait while MSFS runs, and 15 seconds more.
    $deadline = (Get-Date).AddMinutes(10)
    $quietSince = Get-Date
    while (-not ($built = Find-Built) -and (Get-Date) -lt $deadline) {
        if (Get-Process -Name 'FlightSimulator2024' -ErrorAction SilentlyContinue) { $quietSince = Get-Date }
        elseif (((Get-Date) - $quietSince).TotalSeconds -gt 15) { break }
        Start-Sleep -Seconds 1
    }
    if ($built) { break }
    Write-Host "MSFS didn't accept the panel as $hint."
}
if (-not $built) { throw 'The package tool made no panel. What it printed above says why.' }

# The test panel this replaces has the same id.
foreach ($old in $installed, "$community\spyglass-label-test") {
    if (Test-Path $old) { Remove-Item -Recurse -Force $old }
}
Copy-Item -Recurse $built $installed

# What only the SDK can make, for the Windows installer to pack (ADR 0016 rule 9). Commit it if it changed.
$keep = Join-Path $PSScriptRoot 'built'
New-Item -ItemType Directory -Force $keep | Out-Null
Copy-Item "$built\InGamePanels\InGamePanel_SpyglassLabel.spb", "$built\manifest.json",
    "$project\PackageSources\InGamePanels\InGamePanel_SpyglassLabel.xml" $keep
Write-Host "Installed in $installed"
