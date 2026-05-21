param(
    [ValidateSet("all", "functional", "format", "performance", "robustness")]
    [string]$Category = "all",

    [ValidateSet("Debug")]
    [string]$Configuration = "Debug",

    [ValidateSet("Win32")]
    [string]$Platform = "Win32"
)

$ErrorActionPreference = "Stop"

$scriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
Set-Location $scriptDir

$categoryMap = @{
    functional = @(
        @{ Name = "test_lbf_pipeline"; Project = "test_lbf_pipeline.vcxproj"; Exe = "test_lbf_pipeline.exe" },
        @{ Name = "test_lvf_pipeline"; Project = "test_lvf_pipeline.vcxproj"; Exe = "test_lvf_pipeline.exe" }
    )
    format = @(
        @{ Name = "test_lbf_codec"; Project = "test_lbf_codec.vcxproj"; Exe = "test_lbf_codec.exe" },
        @{ Name = "test_lbf_roundtrip_integrity"; Project = "test_lbf_roundtrip_integrity.vcxproj"; Exe = "test_lbf_roundtrip_integrity.exe" },
        @{ Name = "test_lvf_codec"; Project = "test_lvf_codec.vcxproj"; Exe = "test_lvf_codec.exe" }
    )
    performance = @(
        @{ Name = "test_perf_smoke"; Project = "test_perf_smoke.vcxproj"; Exe = "test_perf_smoke.exe" }
    )
    robustness = @(
        @{ Name = "test_lbf_pipeline"; Project = "test_lbf_pipeline.vcxproj"; Exe = "test_lbf_pipeline.exe" },
        @{ Name = "test_lvf_pipeline"; Project = "test_lvf_pipeline.vcxproj"; Exe = "test_lvf_pipeline.exe" }
    )
}

function Get-SelectedTests {
    param([string]$SelectedCategory)

    if ($SelectedCategory -eq "all") {
        $ordered = @("functional", "format", "performance", "robustness")
        $seen = @{}
        $tests = @()
        foreach ($key in $ordered) {
            foreach ($test in $categoryMap[$key]) {
                if (-not $seen.ContainsKey($test.Name)) {
                    $seen[$test.Name] = $true
                    $tests += $test
                }
            }
        }
        return $tests
    }

    return $categoryMap[$SelectedCategory]
}

function Invoke-BuildAndRun {
    param(
        [hashtable]$TestCase,
        [string]$BuildConfiguration,
        [string]$BuildPlatform
    )

    Write-Host ("`n==> [{0}] build" -f $TestCase.Name)
    & msbuild $TestCase.Project "/p:Configuration=$BuildConfiguration" "/p:Platform=$BuildPlatform"
    if ($LASTEXITCODE -ne 0) {
        throw ("Build failed: {0}" -f $TestCase.Project)
    }

    Write-Host ("==> [{0}] run" -f $TestCase.Name)
    & (Join-Path $scriptDir $TestCase.Exe)
    if ($LASTEXITCODE -ne 0) {
        throw ("Test failed: {0}" -f $TestCase.Exe)
    }
}

$selectedTests = Get-SelectedTests -SelectedCategory $Category
Write-Host ("Selected category: {0}" -f $Category)
Write-Host ("Configuration: {0} | Platform: {1}" -f $Configuration, $Platform)

foreach ($test in $selectedTests) {
    Invoke-BuildAndRun -TestCase $test -BuildConfiguration $Configuration -BuildPlatform $Platform
}

Write-Host "`nAll selected tests completed successfully."
