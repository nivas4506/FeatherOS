# Build FeatherOS bootable ISO inside a reproducible Docker container (Windows PowerShell)
$ErrorActionPreference = "Stop"
$RootDir = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path

docker build -t featheros-builder $RootDir
docker run --rm --privileged -v "${RootDir}:/workspace" featheros-builder
