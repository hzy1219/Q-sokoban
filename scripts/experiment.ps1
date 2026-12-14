param(
    [string]$Exe = ".\build\sokoban.exe",
    [string]$Run = ("run-" + (Get-Date -Format "yyyyMMdd-HHmmss")),
    [switch]$LongStepsOnly
)
$ErrorActionPreference = "Stop"
if ($Run -notmatch '^[a-zA-Z0-9_-]+$') { throw "Invalid run id" }
$bin = (Resolve-Path -LiteralPath $Exe).Path
$root = Split-Path $PSScriptRoot
$dir = Join-Path $root "results\$Run"
New-Item -Path $dir -ItemType Directory | Out-Null
$utf8 = [Text.UTF8Encoding]::new($false)
function Invoke-SolverRecord([string]$name, [string[]]$params) {
    $file = Join-Path $dir "$name.csv"
    $lines = & $bin @params
    if ($LASTEXITCODE -ne 0 -or $lines.Count -lt 2) { throw "Failed $params" }
    if (Test-Path -LiteralPath $file) { $lines = $lines[1..($lines.Count-1)] }
    [IO.File]::AppendAllText($file,($lines -join [char]10)+[char]10,$utf8)
    [IO.File]::AppendAllText((Join-Path $dir "commands.txt"),"sokoban.exe $params"+[char]10,$utf8)
}
$manifest = @("Date $(Get-Date -Format o)", "OS $([Environment]::OSVersion.VersionString)",
    "CPU $env:PROCESSOR_IDENTIFIER", "EXE $((Get-FileHash $bin).Hash)", "C++11 Ninja Release",
    "$(& g++ -dumpversion)", "$(& cmake --version | Select-Object -First 1)")
Get-ChildItem (Join-Path $root "src") -Recurse -File | Sort-Object FullName | ForEach-Object {
    $manifest += "$((Get-FileHash $_.FullName).Hash) $($_.FullName.Substring($root.Length+1))"
}
[IO.File]::WriteAllLines((Join-Path $dir "environment.txt"),[string[]]$manifest,$utf8)
function Complete-Run([string[]]$files) {
    foreach ($name in ($files + @('commands.txt','environment.txt'))) {
        [IO.File]::AppendAllText((Join-Path $dir "SHA256.txt"),"$((Get-FileHash (Join-Path $dir $name)).Hash)  $name"+[char]10,$utf8)
    }
    Write-Output $dir
}
if ($LongStepsOnly) {
    foreach ($dead in 0,1) {
        foreach ($shape in 0,1) {
            Invoke-SolverRecord diagnostic @('--train',13,'max_steps=240',"prune=$dead","shape=$shape",'seeds=20')
        }
    }
    Complete-Run @('diagnostic.csv')
    return
}
foreach ($id in (1..17 + 101..105)) {
    foreach ($prune in 0,1) { Invoke-SolverRecord bfs @('--bfs',$id,1200000,$prune) }
}
foreach ($round in 1..5) {
    foreach ($id in 1,102,17) {
        foreach ($prune in ($round%2),(1-$round%2)) {
            Invoke-SolverRecord bfs @('--bfs',$id,2430000,$prune)
        }
    }
}
foreach ($id in 1,102) {
    foreach ($budget in 100,500,1000,2000,5000,10000) {
        foreach ($dead in 0,1) {
            foreach ($shape in 0,1) {
                Invoke-SolverRecord learning @('--train',$id,"train_episodes=$budget","prune=$dead","shape=$shape",'seeds=20')
            }
        }
    }
    Invoke-SolverRecord learning @('--train',$id,'algo=sarsa','seeds=20')
}
foreach ($id in 105,101,103,3,6,17) {
    Invoke-SolverRecord learning @('--train',$id,'seeds=20')
}
# Failure diagnostics are separate from the original study, with the same defaults and seeds.
foreach ($id in 2,9,10,11,12,13) {
    Invoke-SolverRecord extended_bfs @('--bfs',$id,3000000,1)
}
foreach ($id in (2..17 + 104)) {
    foreach ($dead in 0,1) {
        foreach ($shape in 0,1) {
            if ($id -in 3,6,17 -and !$dead -and !$shape) { continue }
            Invoke-SolverRecord diagnostic @('--train',$id,"prune=$dead","shape=$shape",'seeds=20')
        }
    }
}
foreach ($id in 3,6,17) {
    Invoke-SolverRecord diagnostic @('--train',$id,'prune=1','shape=1','train_episodes=20000','seeds=20')
}
Invoke-SolverRecord diagnostic @('--train',1,'max_steps=23','seeds=20')
Complete-Run @('bfs.csv','learning.csv','extended_bfs.csv','diagnostic.csv')
