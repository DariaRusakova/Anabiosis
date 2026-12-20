param([string[]]$Only)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path "$PSScriptRoot/..").Path
$editor = 'C:\Program Files\Epic Games\UE_5.7\Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$tests = @(
    @{Name='Quest'; Args=@('-QuestSmoke')},
    @{Name='Economy'; Args=@('-EconomySmoke')},
    @{Name='Shop'; Args=@('-ShopSmoke')},
    @{Name='Labels'; Args=@('-FragmentLabelSmoke')},
    @{Name='Portal'; Args=@('-PortalEscapeSmoke')},
    @{Name='Death1'; Args=@('-DeathLimitSmoke','-DeathLimit=1')},
    @{Name='Death3'; Args=@('-DeathLimitSmoke','-DeathLimit=3')},
    @{Name='Death5'; Args=@('-DeathLimitSmoke','-DeathLimit=5')},
    @{Name='Menu'; Map='L_Main_menu'; Args=@('-PortalEscapeSmoke','-PortalSmokeFromMenu')},
    @{Name='Weapons'; Args=@('-MergeWeaponSmoke'); Width=1920; Height=1080},
    @{Name='Contracts'; Args=@('-MergeContractSmoke')}
)
foreach ($test in $tests) {
    if ($Only -and $test.Name -notin $Only) { continue }
    $map = if ($test.Map) {$test.Map} else {'L_VisualPolish'}
    $name = $test.Name
    $log = "$root\Saved\Merge-$name.log"
    $width = if ($test.Width) {$test.Width} else {1280}
    $height = if ($test.Height) {$test.Height} else {720}
    $params = @(
        ('"{0}\Anabiosis.uproject"' -f $root), "/Game/Maps/$map", '-game',
        '-RenderOffscreen',"-ResX=$width","-ResY=$height",'-windowed','-ForceRes','"-ExecCmds=t.MaxFPS 60"',
        '-unattended','-NoLiveCoding','-nosound','-nop4','-nosplash',
        ('"-abslog={0}"' -f $log)
    ) + $test.Args
    $process = Start-Process -FilePath $editor -ArgumentList $params -PassThru -WindowStyle Hidden
    if (!$process.WaitForExit(240000)) {
        $process.Kill()
        $process.WaitForExit()
        Write-Output "$name TIMEOUT"
    } else {
        Write-Output "$name exit=$($process.ExitCode)"
    }
    if (Test-Path $log) {
        Select-String -Path $log -Pattern 'SMOKE (PASS|FAIL)|Accessed None|Fatal error|SHOP (buy|quest|resume)' | ForEach-Object {$_.Line}
    }
}
