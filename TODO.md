# TODO

## clox 16장: 남은 버그 (2026-12-17 발견)

빌드는 되지만 출력이 틀린 버그. 자세한 설명과 실제 출력은 [docs/clox-16-scanning.md](docs/clox-16-scanning.md) §12.

- [ ] `clox/compiler.c`: 줄 번호가 하나씩 밀려서 찍힌다 (`-1`, `1`, `2`, ...).
  `printf("%4d ", line)`을 `printf("%4d ", token.line)`으로 바꾼다.
- [ ] `clox/scanner.c` `case 'r'`: `return`이 키워드가 아니라 식별자(19)로 나온다.
  `checkKeyword(1, 5, "etrun", TOKEN_RETURN)`의 오타. `"eturn"`이 맞다.
- [ ] `clox/scanner.c` `case 't'`: `true`가 키워드가 아니라 식별자(19)로 나온다.
  `checkKeyword(2, 2, "true", TOKEN_TRUE)`의 남은 글자가 틀렸다. `"ue"`가 맞다.
- [ ] `clox/main.c`: 실행이 끝날 때마다 `== test chunk ==`가 찍힌다.
  `freeVM()` 뒤에 남은 15장 테스트용 Chunk 코드를 지우고 `return 0;`만 남긴다.

### 고친 뒤 확인

`t.lox`:

```
var x = 1.5;
return true;
print "hi" // c
```

`./build/clox.exe t.lox` 출력이 이렇게 나오면 된다.

```
   1 36 'var'
   | 19 'x'
   | 13 '='
   | 21 '1.5'
   |  8 ';'
   2 32 'return'
   | 35 'true'
   |  8 ';'
   3 31 'print'
   | 20 '"hi"'
   4 39 ''
```
