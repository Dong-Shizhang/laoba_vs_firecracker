# 重新编译 laoba.exe（MinGW-w64 UCRT + 静态 SFML/Box2D）
# v2：-mwindows 生成 GUI 子系统程序（不再弹黑色控制台窗口）；
#     链接 resources（图标 + 版本信息）；补 _setjmp 兼容符号。
$ErrorActionPreference = 'Stop'

$gpp  = 'D:\toolchains\mingw64\bin\g++.exe'
$wrc  = 'D:\toolchains\mingw64\bin\windres.exe'
$SF   = 'D:\toolchains\sfml-ucrt'
$B2   = 'D:\build\box2d-2.4.1\include'
$B2L  = 'D:\build\box2d\lib'

Push-Location $PSScriptRoot
try {
    # 资源：图标 + 版本信息（windres 用 UTF-8 代码页读中文）
    & $wrc -c 65001 -I "$PSScriptRoot\src" -O coff "$PSScriptRoot\src\app.rc" -o "$PSScriptRoot\src\app_res.o"
    if ($LASTEXITCODE -ne 0) { throw "windres failed: $LASTEXITCODE" }

    $compileArgs = @(
        '-std=c++11', '-O2', '-DSFML_STATIC', '-mwindows',
        'src\main.cpp', 'src\setjmp_shim.c', 'src\app_res.o', '-o', 'laoba.exe',
        "-I$SF\include", "-I$B2",
        "-L$SF\lib", "-L$B2L",
        '-Wl,--start-group',
        '-lsfml-graphics-s', '-lsfml-window-s', '-lsfml-audio-s', '-lsfml-system-s',
        '-lbox2d', '-lfreetype', '-lopenal32', '-lFLAC', '-lvorbisenc', '-lvorbisfile', '-lvorbis', '-logg',
        '-Wl,--end-group',
        '-lws2_32', '-lwinmm', '-lgdi32', '-lopengl32', '-lole32',
        '-static', '-static-libgcc', '-static-libstdc++'
    )
    & $gpp @compileArgs
    if ($LASTEXITCODE -ne 0) { throw "build failed, exit code $LASTEXITCODE" }
} finally {
    Pop-Location
}
Write-Host "OK: $(Join-Path $PSScriptRoot 'laoba.exe')"
