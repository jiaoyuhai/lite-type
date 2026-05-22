param(
    [Parameter(ParameterSetName='Download')]
    [switch]$DownloadOnly,

    [Parameter(ParameterSetName='Build')]
    [switch]$Build,

    [Parameter(ParameterSetName='Clean')]
    [switch]$Clean,

    [string]$TargetDir = "$PSScriptRoot\..\external\freetype",
    [string]$RepoUrl = "https://gitee.com/mirrors/freetype2.git",
    [string]$Branch = "master",

    [ValidateSet('Debug', 'Release')]
    [string]$Configuration = 'Release',

    [ValidateSet('Win32', 'x64')]
    [string]$Platform = 'x64'
)

$ErrorActionPreference = 'Stop'
$scriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$TargetDir = [System.IO.Path]::GetFullPath((Join-Path $scriptDir $TargetDir))
$solutionDir = Split-Path $scriptDir -Parent

$script:mutex = $null

function Enter-FreeTypeLock {
    $script:mutex = [System.Threading.Mutex]::new($false, 'Global\LiteType_SetupFreeType')
    try {
        $acquired = $script:mutex.WaitOne(300000)
        if (-not $acquired) {
            throw "Timeout waiting for FreeType setup lock (another instance may be running)"
        }
        Write-Host "Acquired FreeType setup lock" -ForegroundColor DarkGray
    } catch [System.Threading.AbandonedMutexException] {
        Write-Host "Acquired FreeType setup lock (abandoned by previous process)" -ForegroundColor DarkYellow
    }
}

function Exit-FreeTypeLock {
    if ($script:mutex -ne $null) {
        try {
            $script:mutex.ReleaseMutex()
            Write-Host "Released FreeType setup lock" -ForegroundColor DarkGray
        } catch {
        }
        $script:mutex.Dispose()
        $script:mutex = $null
    }
}

function Test-FreetypeExists {
    return (Test-Path (Join-Path $TargetDir 'include\ft2build.h'))
}

function Invoke-DownloadFreetype {
    if (Test-FreetypeExists) {
        Write-Host "FreeType already exists at $TargetDir" -ForegroundColor Green
        return $true
    }

    $parentDir = Split-Path $TargetDir -Parent
    if (-not (Test-Path $parentDir)) {
        New-Item -ItemType Directory -Path $parentDir -Force | Out-Null
    }

    Write-Host "Downloading FreeType from $RepoUrl (branch: $Branch)..." -ForegroundColor Cyan
    git clone --branch $Branch --depth 1 $RepoUrl $TargetDir

    if (-not (Test-FreetypeExists)) {
        Write-Error "Failed to download FreeType to $TargetDir"
        return $false
    }

    Write-Host "FreeType downloaded successfully to $TargetDir" -ForegroundColor Green
    return $true
}

function Invoke-BuildFreetype {
    if (-not (Test-FreetypeExists)) {
        Write-Host "FreeType not found, downloading first..." -ForegroundColor Yellow
        if (-not (Invoke-DownloadFreetype)) {
            throw "Failed to download FreeType"
        }
    }

    $outputDir = Join-Path $solutionDir "$Configuration\$Platform"
    if (-not (Test-Path $outputDir)) {
        New-Item -ItemType Directory -Path $outputDir -Force | Out-Null
    }

    $freetypeLib = Join-Path $outputDir "freetype.lib"

    if (Test-Path $freetypeLib) {
        Write-Host "FreeType library already exists at $freetypeLib" -ForegroundColor Green
        return
    }

    $freetypeProj = Join-Path $TargetDir "builds\windows\vc2010\freetype.vcxproj"
    if (-not (Test-Path $freetypeProj)) {
        throw "FreeType VS project not found at $freetypeProj"
    }

    $ftConfig = if ($Configuration -eq 'Release') { 'Release Static' } else { 'Debug Static' }

    Write-Host "Building FreeType ($ftConfig|$Platform)..." -ForegroundColor Cyan
    & msbuild $freetypeProj "/p:Configuration=$ftConfig" "/p:Platform=$Platform" /t:Build /v:minimal

    if ($LASTEXITCODE -ne 0) {
        throw "Failed to build FreeType with MSBuild"
    }

    $libSource = Join-Path $TargetDir "objs\$Platform\$ftConfig\freetype.lib"
    if (-not (Test-Path $libSource)) {
        $libSource = Get-ChildItem -Path $TargetDir -Recurse -Filter "freetype.lib" | Select-Object -First 1 -ExpandProperty FullName
    }

    if ($libSource -and (Test-Path $libSource)) {
        Copy-Item -Path $libSource -Destination $freetypeLib -Force
        Write-Host "Copied freetype.lib to $outputDir" -ForegroundColor Green
    } else {
        Write-Warning "Could not find freetype.lib after build. Please locate it manually."
    }

    Write-Host "FreeType built successfully!" -ForegroundColor Green
}

function Invoke-CleanFreetype {
    if (Test-Path $TargetDir) {
        Write-Host "Removing FreeType from $TargetDir..." -ForegroundColor Yellow
        Remove-Item -Path $TargetDir -Recurse -Force
        Write-Host "FreeType removed successfully" -ForegroundColor Green
    } else {
        Write-Host "FreeType not found at $TargetDir" -ForegroundColor Yellow
    }

    foreach ($config in @('Debug', 'Release')) {
        foreach ($plat in @('x64', 'Win32')) {
            $libPath = Join-Path $solutionDir "$config\$plat\freetype.lib"
            if (Test-Path $libPath) {
                Remove-Item -Path $libPath -Force
                Write-Host "Removed freetype.lib from $config\$plat directory" -ForegroundColor Green
            }
        }
    }
}

try {
    if ($Clean) {
        Invoke-CleanFreetype
    } else {
        Enter-FreeTypeLock
        if ($Build) {
            Invoke-BuildFreetype
        } else {
            Invoke-DownloadFreetype | Out-Null
        }
    }
} finally {
    Exit-FreeTypeLock
}
