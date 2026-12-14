param(
    [string]$Build = "bin",
    [string]$Name = "Q-sokoban-作业提交"
)
$ErrorActionPreference = "Stop"
if ($Name -notmatch '^[\p{L}\p{N}_-][\p{L}\p{N}_.-]*$') { throw "Invalid package name" }
$root = Split-Path $PSScriptRoot
if (-not [IO.Path]::IsPathRooted($Build)) { $Build = Join-Path $root $Build }
$exe = (Resolve-Path -LiteralPath (Join-Path $Build 'sokoban.exe')).Path
$dist = Join-Path $root 'dist'
New-Item -ItemType Directory -Path $dist -Force | Out-Null
$zipPath = Join-Path $dist "$Name.zip"
$temporaryZip = Join-Path $dist "$Name.pending.zip"
if (Test-Path -LiteralPath $temporaryZip) { throw "Pending package already exists: $temporaryZip" }
$stage = Join-Path ([IO.Path]::GetTempPath()) ("qsokoban-package-" + [guid]::NewGuid().ToString('N'))
$project = Join-Path $stage 'Q-sokoban'
try {
    New-Item -ItemType Directory -Path $project | Out-Null
    foreach ($part in 'src','tests','scripts','docs','results','policies','CMakeLists.txt','README.md','.clang-format','.gitignore') {
        Copy-Item -LiteralPath (Join-Path $root $part) -Destination $project -Recurse
    }
    foreach ($cache in @(Get-ChildItem -LiteralPath $project -Directory -Recurse -Filter '__pycache__')) {
        if (-not $cache.FullName.StartsWith($project + '\', [StringComparison]::OrdinalIgnoreCase)) { throw 'Unsafe cache path' }
        Remove-Item -LiteralPath $cache.FullName -Recurse -Force
    }
    Get-ChildItem -LiteralPath $project -File -Recurse | Where-Object {
        $_.Name -like '*.pyc' -or $_.Name -like '*.tmp' -or $_.Name -like 'local-*.qsb'
    } | Remove-Item -Force
    $app = Join-Path $project 'bin'
    New-Item -ItemType Directory -Path $app | Out-Null
    Copy-Item -LiteralPath $exe -Destination $app
    Copy-Item -LiteralPath (Join-Path $root 'policies') -Destination $app -Recurse
    Copy-Item -LiteralPath (Join-Path $root 'bin/快速开始.txt') -Destination $app
    $manifest = Get-ChildItem -LiteralPath $project -Recurse -File | Sort-Object FullName | ForEach-Object {
        $relative = $_.FullName.Substring($project.Length + 1).Replace('\','/')
        "{0}  {1}" -f (Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash, $relative
    }
    [IO.File]::WriteAllLines((Join-Path $project 'SHA256.txt'), [string[]]$manifest, [Text.UTF8Encoding]::new($false))
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    [IO.Compression.ZipFile]::CreateFromDirectory($stage, $temporaryZip, [IO.Compression.CompressionLevel]::Optimal, $false)
    Move-Item -LiteralPath $temporaryZip -Destination $zipPath -Force
    Get-FileHash -LiteralPath $zipPath -Algorithm SHA256 | Format-List
}
finally {
    $resolvedStage = [IO.Path]::GetFullPath($stage)
    $tempRoot = [IO.Path]::GetFullPath([IO.Path]::GetTempPath()).TrimEnd('\') + '\'
    if ($resolvedStage.StartsWith($tempRoot, [StringComparison]::OrdinalIgnoreCase) -and
        (Split-Path -Leaf $resolvedStage) -like 'qsokoban-package-*') {
        Remove-Item -LiteralPath $resolvedStage -Recurse -Force
    }
}
