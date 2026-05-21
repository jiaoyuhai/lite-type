[CmdletBinding()]
param(
    [Parameter(Mandatory = $false)]
    [string]$LeftFile,

    [Parameter(Mandatory = $false)]
    [string]$RightFile,

    [Parameter(Mandatory = $false)]
    [string]$DumpFile,

    [Parameter(Mandatory = $false)]
    [int]$ContextBytes = 16
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

function Read-Bytes {
    param(
        [Parameter(Mandatory = $true)]
        [string]$Path
    )

    if (-not (Test-Path -LiteralPath $Path)) {
        throw "File not found: $Path"
    }

    return [System.IO.File]::ReadAllBytes((Resolve-Path -LiteralPath $Path))
}

function Format-HexLine {
    param(
        [Parameter(Mandatory = $true)]
        [byte[]]$Bytes,

        [Parameter(Mandatory = $true)]
        [int]$Offset,

        [Parameter(Mandatory = $true)]
        [int]$Count
    )

    $slice = $Bytes[$Offset..($Offset + $Count - 1)]
    $hex = ($slice | ForEach-Object { $_.ToString('X2') }) -join ' '
    return ('{0:X8}: {1}' -f $Offset, $hex)
}

function Write-HexDump {
    param(
        [Parameter(Mandatory = $true)]
        [byte[]]$Bytes
    )

    $offset = 0
    while ($offset -lt $Bytes.Length) {
        $count = [Math]::Min(16, $Bytes.Length - $offset)
        Write-Output (Format-HexLine -Bytes $Bytes -Offset $offset -Count $count)
        $offset += $count
    }
}

function Compare-Bytes {
    param(
        [Parameter(Mandatory = $true)]
        [byte[]]$Left,

        [Parameter(Mandatory = $true)]
        [byte[]]$Right,

        [Parameter(Mandatory = $true)]
        [int]$Context
    )

    $minLength = [Math]::Min($Left.Length, $Right.Length)
    $firstDiff = -1
    $diffCount = 0

    for ($i = 0; $i -lt $minLength; $i++) {
        if ($Left[$i] -ne $Right[$i]) {
            if ($firstDiff -lt 0) {
                $firstDiff = $i
            }
            $diffCount++
        }
    }

    if ($Left.Length -ne $Right.Length) {
        if ($firstDiff -lt 0) {
            $firstDiff = $minLength
        }
        $diffCount += [Math]::Abs($Left.Length - $Right.Length)
    }

    if ($firstDiff -lt 0) {
        Write-Output 'Binary compare result: MATCH'
        Write-Output ("Length: {0} bytes" -f $Left.Length)
        return
    }

    $contextStart = [Math]::Max(0, $firstDiff - $Context)
    $leftCount = [Math]::Min($Context * 2 + 1, $Left.Length - $contextStart)
    $rightCount = [Math]::Min($Context * 2 + 1, $Right.Length - $contextStart)

    Write-Output 'Binary compare result: DIFFERENT'
    Write-Output ("Left length : {0}" -f $Left.Length)
    Write-Output ("Right length: {0}" -f $Right.Length)
    Write-Output ("First diff  : 0x{0:X8} ({0})" -f $firstDiff)
    Write-Output ("Diff count  : {0}" -f $diffCount)
    Write-Output 'Left context :'
    Write-Output (Format-HexLine -Bytes $Left -Offset $contextStart -Count $leftCount)
    Write-Output 'Right context:'
    Write-Output (Format-HexLine -Bytes $Right -Offset $contextStart -Count $rightCount)
}

if ($DumpFile) {
    Write-HexDump -Bytes (Read-Bytes -Path $DumpFile)
    exit 0
}

if (-not $LeftFile -or -not $RightFile) {
    throw 'Use -DumpFile for hex dump, or provide both -LeftFile and -RightFile for binary compare.'
}

$leftBytes = Read-Bytes -Path $LeftFile
$rightBytes = Read-Bytes -Path $RightFile
Compare-Bytes -Left $leftBytes -Right $rightBytes -Context $ContextBytes
