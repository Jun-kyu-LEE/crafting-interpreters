# jlox 빌드 + 실행
#   .\run.ps1              -> REPL 모드
#   .\run.ps1 test.lox     -> 파일 실행
$ErrorActionPreference = "Stop"
Set-Location $PSScriptRoot
$files = Get-ChildItem -Recurse -Filter *.java src | ForEach-Object FullName
javac -d bin $files
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
java -cp bin com.craftinginterpreters.lox.Lox @args
