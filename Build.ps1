param(
    [Parameter(Mandatory)][string] $CompilerBin,
    [string] $Output = (Join-Path $PSScriptRoot 'TweakGrid.exe')
)
$ErrorActionPreference = 'Stop'
$bin = (Resolve-Path -LiteralPath $CompilerBin).Path
$outputPath = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Output)
$resource = Join-Path $PSScriptRoot 'app.res'
Push-Location -LiteralPath $PSScriptRoot
try {
    & (Join-Path $bin 'x86_64-w64-mingw32-windres.exe') -i app.rc -O coff -o $resource
    if ($LASTEXITCODE -ne 0) { throw 'Resource compilation failed.' }
    $options = @(
        '-std=c++20', '-O2', '-Wall', '-Wextra', '-Wno-missing-field-initializers',
        '-municode', '-mwindows', '-static', '-DUNICODE', '-D_UNICODE', '-D_WIN32_WINNT=0x0A00',
        'bundle.cpp', 'locale.cpp', 'tools.cpp', 'pack.cpp', 'nvidia.cpp', 'setup_queue.cpp', 'engine.cpp', 'eye.cpp',
        'features.cpp', 'main.cpp', $resource, '-o', $outputPath,
        '-ladvapi32', '-lbcrypt', '-lcomctl32', '-ldwmapi', '-lgdi32', '-lole32',
        '-lpowrprof', '-lsetupapi', '-lshell32', '-luxtheme', '-luser32', '-lwtsapi32', '-lcomdlg32', '-luuid', '-liphlpapi', '-lcfgmgr32',
        '-lwbemuuid', '-loleaut32', '-ltaskschd', '-lnetapi32'
    )
    & (Join-Path $bin 'x86_64-w64-mingw32-clang++.exe') @options
    if ($LASTEXITCODE -ne 0) { throw 'C++ compilation failed.' }
} finally {
    if (Test-Path -LiteralPath $resource) { Remove-Item -LiteralPath $resource }
    Pop-Location
}
