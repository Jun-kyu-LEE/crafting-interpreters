# MyLang — 직접 만드는 Interpreter

*Crafting Interpreters*를 따라, 소스 코드가 실행 결과가 되기까지의 과정을
직접 구현하며 이해하는 프로젝트.

책의 내용을 요약하는 것이 아니라, **"왜 이렇게 설계했는가"**에 답할 수 있는 것이 목표다.

## 현재 상태

- [x] 00. Project Overview
- [ ] 01. Language Design — v0.1 스펙 확정 중
- [ ] 02. Lexer
- [ ] 03. Parser / 04. AST
- [ ] 05. Interpreter
- [ ] 06. Runtime
- [ ] 07. Function
- [ ] 08. Class
- [ ] 09. Error Handling

## 실행

VS Code에서 `F5` → `jlox: REPL` 또는 `jlox: test.lox`.

터미널에서:

```bash
cd jlox
./run.sh              # REPL
./run.sh test.lox     # 파일 실행
```

## 문서

- [00. Overview](docs/00-overview.md) — 전체 구조, 로드맵, jlox와 clox의 차이
- [01. Language Design](docs/01-language.md) — 만들 언어의 스펙
- [clox 14. Chunks of Bytecode](docs/clox-14-chunks.md) — 바이트코드, Chunk 동적 배열, 디스어셈블러, 상수 풀, 줄 번호 (14.1~14.6)
- [clox 15. A Virtual Machine](docs/clox-15-vm.md) — VM 구조체, ip, 명령어 실행 루프, 실행 추적 (15.1)
- [clox 16. Scanning on Demand](docs/clox-16-scanning.md) — REPL/파일 실행, 필요할 때 스캔하기, 토큰, 트라이로 키워드 판별 (16.1~16.4)

## 구성

| 디렉터리 | 내용 |
|---|---|
| `jlox/` | 트리 순회 인터프리터 (Java, 책 Part II) |
| `clox/` | 바이트코드 VM (C, 책 Part III) — 예정 |
| `docs/` | 단계별 정리 |
| `experiments/` | 직접 해본 실험 기록 |
