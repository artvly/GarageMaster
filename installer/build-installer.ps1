param(
    [string]$QtDir = 'C:/Qt/6.5.3/mingw_64',
    [string]$MinGwDir = 'C:/Qt/Tools/mingw1120_64',
    [string]$Iscc = '',
    [switch]$StageOnly
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$buildDir = Join-Path $root 'build-installer'
$qtBin = Join-Path $QtDir 'bin'
$compilerBin = Join-Path $MinGwDir 'bin'
$previousPath = $env:PATH

if (!$StageOnly -and !$Iscc) {
    $onPath = Get-Command ISCC.exe -ErrorAction SilentlyContinue
    if ($onPath) {
        $Iscc = $onPath.Source
    } else {
        $Iscc = Join-Path ${env:ProgramFiles(x86)} 'Inno Setup 6/ISCC.exe'
    }
}
if (!$StageOnly -and !(Test-Path -LiteralPath $Iscc -PathType Leaf)) {
    throw 'Install Inno Setup 6.3 or later and pass the full ISCC.exe path with -Iscc.'
}

$cmake = Get-Content -LiteralPath (Join-Path $root 'CMakeLists.txt') -Raw
$version = [regex]::Match($cmake, '(?m)^\s*VERSION\s+(\d+\.\d+\.\d+)').Groups[1].Value
if (!$version) { throw 'Project version not found in CMakeLists.txt.' }

try {
    $env:PATH = "$qtBin;$compilerBin;$previousPath"
    $configuration = @('-G', 'MinGW Makefiles', "-DCMAKE_PREFIX_PATH=$QtDir",
        "-DCMAKE_CXX_COMPILER=$compilerBin/g++.exe", '-DCMAKE_BUILD_TYPE=Release', '-DGM_BUILD_TESTS=OFF')
    & cmake -S $root -B $buildDir @configuration
    if ($LASTEXITCODE -ne 0) { throw 'CMake configuration failed.' }
    & cmake --build $buildDir --parallel 4
    if ($LASTEXITCODE -ne 0) { throw 'Release build failed.' }

    $payload = Join-Path $buildDir ('payload-' + [guid]::NewGuid().ToString('N'))
    New-Item -ItemType Directory -Path $payload | Out-Null
    Copy-Item -LiteralPath (Join-Path $buildDir 'GarageMaster.exe'), (Join-Path $root 'LICENSE') -Destination $payload
    $plugins = @('platforms/qwindows.dll', 'sqldrivers/qsqlite.dll')
    & (Join-Path $qtBin 'windeployqt.exe') --qmake (Join-Path $qtBin 'qmake.exe') --release --no-translations (Join-Path $payload 'GarageMaster.exe')
    if ($LASTEXITCODE -ne 0) {
        Write-Warning 'windeployqt failed. Copying the dependencies of the supported Qt 6.5.3 MinGW build.'
        foreach ($module in 'Core', 'Gui', 'Network', 'PrintSupport', 'Sql', 'Widgets') {
            Copy-Item -LiteralPath (Join-Path $qtBin "Qt6$module.dll") -Destination $payload
        }
        foreach ($runtime in 'libgcc_s_seh-1.dll', 'libstdc++-6.dll', 'libwinpthread-1.dll') {
            Copy-Item -LiteralPath (Join-Path $compilerBin $runtime) -Destination $payload
        }
    }
    foreach ($plugin in $plugins) {
        if (!(Test-Path -LiteralPath (Join-Path $payload $plugin) -PathType Leaf)) {
            $pluginDir = Join-Path $payload (Split-Path -Parent $plugin)
            New-Item -ItemType Directory -Path $pluginDir -Force | Out-Null
            Copy-Item -LiteralPath (Join-Path $QtDir "plugins/$plugin") -Destination $pluginDir
        }
    }
    Set-Content -LiteralPath (Join-Path $payload 'qt.conf') -Value @('[Paths]', 'Plugins = .') -Encoding ascii
    Write-Output "Application files: $payload"
    if (!$StageOnly) {
        & $Iscc "/DAppVersion=$version" "/DPayloadDir=$payload" (Join-Path $PSScriptRoot 'GarageMaster.iss')
        if ($LASTEXITCODE -ne 0) { throw 'Inno Setup compilation failed.' }
    }
} finally {
    $env:PATH = $previousPath
}
