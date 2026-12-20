[CmdletBinding(DefaultParameterSetName='Inspect')]
param(
    [Parameter(Mandatory,ParameterSetName='Inspect')][string]$Asset,
    [Parameter(Mandatory,ParameterSetName='Edit')][string]$Request,
    [Parameter(ParameterSetName='Edit')][switch]$Save,
    [string]$Engine = 'C:\Program Files\Epic Games\UE_5.7'
)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path "$PSScriptRoot\..\..").Path
$dir = "$root\Saved\BlueprintBridge"
[void][IO.Directory]::CreateDirectory($dir)
$job = "$dir\$([guid]::NewGuid())"
if ($Asset) {
    $Request = "$job.request.json"
    @{asset=$Asset} | ConvertTo-Json | Set-Content -LiteralPath $Request -Encoding UTF8
}
$Request = (Resolve-Path -LiteralPath $Request).Path
$arguments = @(
    "$root\Anabiosis.uproject", '-run=BlueprintBridge', "-Request=$Request",
    "-ResultFile=$job.json", "-abslog=$job.log", '-unattended', '-nullrhi',
    '-nosound', '-nop4', '-nosplash', '-NoAutoSave'
)
if ($Save) {
    if (Get-Process -Name UnrealEditor -ErrorAction SilentlyContinue) {
        throw 'Close Unreal Editor before writing assets.'
    }
    $arguments += '-BridgeSave'
}
$lock = [IO.File]::Open("$dir\run.lock",'OpenOrCreate','ReadWrite','None')
try {
    & "$Engine\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" @arguments | Out-Null
    $code = $LASTEXITCODE
    if (!(Test-Path "$job.json")) { throw "No response ($code). See $job.log" }
    $result = Get-Content "$job.json" -Raw -Encoding UTF8 | ConvertFrom-Json
    Write-Output "$job.json"
    if (!$result.ok -or $code) { throw "$($result.error) UE exit $code. See $job.log" }
} finally {
    $lock.Dispose()
}
