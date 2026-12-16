# Compare the locally built ASIs with the standalone download contents.
$ErrorActionPreference = 'Stop'
$release = Get-Content -LiteralPath (Join-Path $PSScriptRoot 'standalone-releases.json') -Raw | ConvertFrom-Json
foreach ($name in 'SuperJump_DoubleJump', 'SuperJump_Keypress', 'SuperJump_ThirdPalm') {
    $record = $release.artifacts.$name
    $file = Get-Item -LiteralPath (Join-Path $PSScriptRoot $record.output)
    $hash = (Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash
    if ($hash -ne $record.asi_sha256) {
        throw "Different build for $name. Expected $($record.asi_sha256), found $hash. Check your toolchain and source revision."
    }
    if ($file.Name -ne "$name.asi" -or $file.VersionInfo.FileVersion -ne $record.version -or $file.VersionInfo.ProductVersion -ne $record.version) {
        throw "Version or filename mismatch for $name"
    }
    Write-Output "PASS $name $($record.version) $hash"
}
