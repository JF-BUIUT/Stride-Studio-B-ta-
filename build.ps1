$ErrorActionPreference="Stop"
Set-Location $PSScriptRoot
$env:Path="$PWD\deps\w64devkit\bin;$env:Path"
$ray="deps/raylib-5.5_win64_mingw-w64"
if (!(Test-Path deps/ufbx.o)) { gcc -O2 -c deps/ufbx.c -o deps/ufbx.o }
g++ -std=c++17 -O2 -Ideps/physics/mujoco/include -c dynamics.cpp -o deps/dynamics.o
if ($LASTEXITCODE) {throw "Physics compilation"}
g++ -std=c++17 -O2 -static deps/dynamics.o -mwindows -Ideps "-I$ray/include" main.cpp encoder.cpp deps/ufbx.o "-L$ray/lib" -lraylib -lopengl32 -lgdi32 -lwinmm -lcomdlg32 -o StrideNext.exe
if ($LASTEXITCODE) {throw "Compilation"}
# A running Stride can be renamed but not replaced: keep one previous version, or one more while it is still open.
if (Test-Path Stride.exe) {
 try {Move-Item -LiteralPath Stride.exe -Destination deps/Stride-old.exe -Force}
 catch {Move-Item -LiteralPath Stride.exe -Destination ("deps/Stride-"+[guid]::NewGuid().ToString("N")+".exe")}
}
Rename-Item -LiteralPath StrideNext.exe -NewName Stride.exe
