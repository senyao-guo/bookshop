# 用 Qt 6.8.3 + MinGW 13.1 构建管理端
$ErrorActionPreference = "Stop"

$QtDir   = "D:\Program Files\Qt\6.8.3\mingw_64"
$MingwDir = "D:\Program Files\Qt\Tools\mingw1310_64"

$env:PATH = "$QtDir\bin;$MingwDir\bin;$env:PATH"
$env:QT_PLUGIN_PATH = "$QtDir\plugins"

Push-Location $PSScriptRoot
try {
    & "$QtDir\bin\qmake.exe" bookshop.pro
    if ($LASTEXITCODE -ne 0) { throw "qmake failed" }

    & "$MingwDir\bin\mingw32-make.exe" -j8
    if ($LASTEXITCODE -ne 0) { throw "make failed" }

    $exe = Join-Path $PSScriptRoot "release\bookshop.exe"
    if (-not (Test-Path $exe)) { $exe = Join-Path $PSScriptRoot "bookshop.exe" }

    if (Test-Path $exe) {
        & "$QtDir\bin\windeployqt.exe" --no-translations --no-opengl-sw --no-system-d3d-compiler $exe | Out-Null
        Write-Host "构建完成：$exe"
    } else {
        throw "未找到生成的 bookshop.exe"
    }
}
finally {
    Pop-Location
}
