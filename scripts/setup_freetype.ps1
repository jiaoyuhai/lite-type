param(
    [string]$TargetDir = "$PSScriptRoot\..\external\freetype",
    [string]$RepoUrl = "https://gitee.com/mirrors/freetype2.git",
    [string]$Branch = "master"
)

if (-not (Test-Path $TargetDir)) {
    Write-Host "Downloading FreeType from $RepoUrl..."
    git clone --branch $Branch --depth 1 $RepoUrl $TargetDir
    Write-Host "FreeType downloaded to $TargetDir"
} else {
    Write-Host "FreeType already exists at $TargetDir"
}
