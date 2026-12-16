# Point BuildDir to the aggregate Release build directory.
param([string]$BuildDir = (Join-Path $PSScriptRoot '../../build/cdal'))
$ErrorActionPreference = 'Stop'
$release = Get-Content -LiteralPath (Join-Path $PSScriptRoot 'cdal-releases.json') -Raw | ConvertFrom-Json
foreach ($entry in $release.artifacts.PSObject.Properties) {
    $record = $entry.Value
    $file = Get-Item -LiteralPath (Join-Path $BuildDir $record.output)
    $hash = (Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash
    if ($hash -ne $record.asi_sha256) {
        throw "Build mismatch for $($file.Name). Expected $($record.asi_sha256), found $hash."
    }
    $info = $file.VersionInfo
    if ($file.BaseName -ne $entry.Name -or $info.OriginalFilename -ne $file.Name -or
        $info.FileVersion -ne $record.version -or $info.ProductVersion -ne $record.version) {
        throw "Version or filename mismatch for $($file.Name)"
    }
    Write-Output "PASS $($file.Name) $($record.version) $hash"
}
