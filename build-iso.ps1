# Builds the Wild OS ISO into .\out using the builder container.
# Requires Docker Desktop with the WSL 2 backend.
# .\build-iso.ps1 --incremental reuses the last build (see build\incremental.sh).
$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot

docker build --pull=false -t wildos-builder build
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

# out may be a junction to another drive (ISOs are 2-3 GB each). Docker cannot
# follow junctions in bind mounts, so mount the real folder.
$out = Join-Path $PSScriptRoot 'out'
if (-not (Test-Path $out)) { New-Item -ItemType Directory $out | Out-Null }
$outItem = Get-Item $out
if ($outItem.LinkType -eq 'Junction') { $out = $outItem.Target | Select-Object -First 1 }

$envFlags = @()
if ($env:WILDOS_BUILD_MEMORY) {
    $memFlags = @('--memory', $env:WILDOS_BUILD_MEMORY, '--memory-swap', $env:WILDOS_BUILD_MEMORY)
} else {
    $memFlags = @('--memory', '10g', '--memory-swap', '10g')
}
foreach ($v in @('WILDOS_PATCH_COUNTS', 'WILDOS_ONLY', 'WILDOS_PACKAGES_FROM', 'WILDOS_REBUILDS_FROM')) {
    $val = [Environment]::GetEnvironmentVariable($v)
    if ($val) {
        $envFlags += '-e'
        $envFlags += "$v=$val"
    }
}

if (($args.Count -gt 0 -and $args[0] -eq '--fetch-rebuilds') -or $env:WILDOS_REBUILDS_FROM) {
    docker run --rm @envFlags `
        -v "${PSScriptRoot}:/src:ro" `
        -v wildos-rebuilds:/rebuilds `
        wildos-builder bash /src/tools/fetch-rebuilds.sh
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    if ($args.Count -gt 0 -and $args[0] -eq '--fetch-rebuilds') { exit 0 }
}

docker run --rm --privileged @memFlags @envFlags `
    -v "${PSScriptRoot}:/src:ro" `
    -v "${out}:/out" `
    -v wildos-work:/work `
    -v wildos-cache:/cache `
    -v wildos-rebuilds:/rebuilds `
    -v wildos-ccache:/ccache `
    wildos-builder bash /src/build/build.sh @args
exit $LASTEXITCODE
