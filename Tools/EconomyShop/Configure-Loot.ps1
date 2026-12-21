$ErrorActionPreference = 'Stop'
$Project = (Resolve-Path "$PSScriptRoot/../..").Path
$Bridge = "$Project/Tools/BlueprintBridge/Bridge.ps1"
$Directory = "$Project/Saved/EconomyShop"
[void][IO.Directory]::CreateDirectory($Directory)
function Get-BlueprintReport([string]$Asset) {
    $Result = & $Bridge -Asset $Asset
    Get-Content -LiteralPath $Result -Raw -Encoding UTF8 | ConvertFrom-Json
}
function Save-BlueprintRequest([string]$Name, [hashtable]$Request) {
    $Path = "$Directory/$Name.json"
    $Request | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $Path -Encoding UTF8
    & $Bridge -Request $Path -Save
}
$Base = '/Game/Enemy/BP_EnemyAI'
$Report = Get-BlueprintReport $Base
if ($Report.variables.name -notcontains 'CoinDrop') {
    Save-BlueprintRequest 'coin-variable' @{
        asset=$Base
        ops=@(@{op='variable';name='CoinDrop';type='int';value='0';instance_editable=$true})
    }
}
$Health = '/Game/Enemy/BPC_Health'
$Report = Get-BlueprintReport $Health
$Graph = $Report.graphs | Where-Object name -eq 'EventGraph'
if ($Graph.nodes.title -notcontains 'DropEnemyCoins') {
    $Death = @($Graph.nodes | Where-Object {$_.class -eq 'K2Node_CallDelegate' -and $_.title -eq 'Call On Death'})
    if ($Death.Count -ne 1) { throw 'Expected exactly one BPC_Health death broadcast' }
    $Exec = ($Death[0].pins | Where-Object name -eq 'execute').links
    $Owner = ($Death[0].pins | Where-Object name -eq 'DeadActor').links
    if ($Exec.Count -ne 1 -or $Owner.Count -ne 1) { throw 'Unexpected death graph wiring' }
    $Target = $Death[0].id + ':execute'
    Save-BlueprintRequest 'drop-on-death' @{
        asset=$Health
        graph='EventGraph'
        ops=@(
            @{op='call';id='dropCoins';class='/Script/Anabiosis.SoulLootLibrary';name='DropEnemyCoins';x=2800;y=350}
            @{op='unlink';from=$Exec[0];to=$Target}
            @{op='link';from=$Exec[0];to='dropCoins:execute'}
            @{op='link';from=$Owner[0];to='dropCoins:Enemy'}
            @{op='link';from='dropCoins:then';to=$Target}
        )
    }
}
$Rewards = [ordered]@{
    '/Game/Enemy/BP_EnemyDemon'=20
    '/Game/Enemy/BP_EnemyAngel'=22
    '/Game/VisualPolish/BP_EnemyDemonNormal'=20
    '/Game/VisualPolish/BP_EnemyDemonFast'=25
    '/Game/VisualPolish/BP_EnemyAngelNormal'=22
    '/Game/VisualPolish/BP_EnemyAngelFlying'=30
    '/Game/Enemy/BP_FlyingAngel'=30
    '/Game/Enemy/BP_FlyingDemon'=30
}
foreach ($Asset in $Rewards.Keys) {
    $Report = Get-BlueprintReport $Asset
    if ($Report.coin_drop -ne $Rewards[$Asset]) {
        Save-BlueprintRequest ($Asset.Split('/')[-1]) @{asset=$Asset;integer_defaults=@{CoinDrop=$Rewards[$Asset]}}
        $Report = Get-BlueprintReport $Asset
    }
    if ($Report.coin_drop -ne $Rewards[$Asset]) { throw "Incorrect coin drop after reload $Asset" }
    Write-Output "$Asset parent=$($Report.parent) coins=$($Report.coin_drop) errors=$($Report.errors)"
}
Get-BlueprintReport $Health | Select-Object ok,errors,warnings
Get-BlueprintReport $Base | Select-Object ok,errors,warnings
