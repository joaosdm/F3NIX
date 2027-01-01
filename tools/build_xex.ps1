param(
    [string]$XedkDir = $env:XEDK_DIR
)

$ErrorActionPreference = "Stop"

$RepoDir = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
if ([string]::IsNullOrWhiteSpace($XedkDir)) {
    $XedkDir = Join-Path (Split-Path $RepoDir -Parent) "xedk_sdk\extracted\XDK"
}
$XedkDir = (Resolve-Path $XedkDir).Path

$Jul12Dir = Join-Path $XedkDir "TechPreview\Jul12Compiler"
$ClExe    = Join-Path $Jul12Dir "bin\win32\cl.exe"
$LinkExe  = Join-Path $Jul12Dir "bin\win32\link.exe"
$ImageXex = Join-Path $XedkDir "bin\win32\imagexex.exe"

foreach ($tool in @($ClExe, $LinkExe, $ImageXex)) {
    if (-not (Test-Path $tool)) {
        throw "Required XEDK tool not found: $tool"
    }
}

$BuildDir = Join-Path $RepoDir "build"
$ObjDir   = Join-Path $BuildDir "obj"
New-Item -ItemType Directory -Force -Path $ObjDir | Out-Null

$env:INCLUDE = "$Jul12Dir\include\xbox;$XedkDir\include\xbox"
$env:LIB     = "$Jul12Dir\lib\xbox;$XedkDir\lib\xbox"
$env:PATH    = "$Jul12Dir\bin\win32;$XedkDir\bin\win32;$env:PATH"

$SrcFiles = Get-ChildItem -Path (Join-Path $RepoDir "src") -Filter "*.cpp" | Sort-Object Name
if ($SrcFiles.Count -eq 0) {
    throw "No .cpp files found in $RepoDir\src"
}

Write-Host "=== Compiling $($SrcFiles.Count) F3NIX C++ sources for Xbox 360 (PowerPC) ==="
$SrcPaths = $SrcFiles | ForEach-Object { $_.FullName }
& $ClExe /nologo /c /O2 /MT /EHsc /D_XBOX /DNDEBUG /W3 "/Fo$ObjDir\" @SrcPaths
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

Write-Host "=== Linking F3NIX.exe ==="
$ObjPaths = $SrcFiles | ForEach-Object { Join-Path $ObjDir ($_.BaseName + ".obj") }
$ExePath  = Join-Path $BuildDir "F3NIX.exe"
& $LinkExe /nologo "/OUT:$ExePath" `
    "/LIBPATH:$Jul12Dir\lib\xbox" `
    "/LIBPATH:$XedkDir\lib\xbox" `
    @ObjPaths `
    d3d9.lib d3dx9.lib xapilib.lib xaudio2.lib xnet.lib xboxkrnl.lib libcMT.lib libcpMT.lib
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

Write-Host "=== Building F3NIX.xex ==="
$XexPath = Join-Path $BuildDir "F3NIX.xex"
& $ImageXex /nologo "/out:$XexPath" $ExePath
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

$Info = Get-Item $XexPath
$Hash = (Get-FileHash $XexPath -Algorithm SHA256).Hash
Write-Host "=== BUILD SUCCESS: $XexPath ($($Info.Length) bytes, SHA256: $Hash) ==="
