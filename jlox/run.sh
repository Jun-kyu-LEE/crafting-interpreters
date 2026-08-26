#!/usr/bin/env bash
# jlox 빌드 + 실행
# 사용법:
#   ./run.sh              -> REPL 모드
#   ./run.sh script.mylang -> 파일 실행
set -e
cd "$(dirname "$0")"
javac -d build $(find src -name "*.java")
java -cp build mylang.Lox "$@"
