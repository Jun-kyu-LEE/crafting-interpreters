# jlox 빌드 + 실행
#   .\run.ps1              -> REPL 모드
#   .\run.ps1 script.mylang -> 파일 실행
$ErrorActionPreference = "Stop"
Set-Location $PSScriptRoot
$files = Get-ChildItem -Recurse -Filter *.java src | ForEach-Object FullName
javac -d build $files
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
java -cp build mylang.Lox @args
