# clox 16. Scanning on Demand (16.1 ~ 16.4)

16장 전체 정리. 소스 코드를 토큰으로 자르는 스캐너를 만든다.

## 0. 지금 무엇을 하고 있는가

```
소스 코드 → [스캐너 16장] → [컴파일러 17장] → Chunk(바이트코드) → [VM 15장] → 결과
              지금 여기        (아직 껍데기)       14장에서 만듦       15장에서 만듦
```

- 15장까지는 소스 코드가 없었다. `main.c`에서 Chunk를 손으로 만들어 VM에 넣었다.
- 16장부터 진짜 입력이 들어온다. 파일이나 REPL에서 **문자열**을 받는다.
- 16장의 일: 그 문자열을 **토큰**으로 자른다. `var x = 1.5;` → `var`, `x`, `=`, `1.5`, `;`.
- 컴파일러는 아직 없다. 그래서 `compile()`은 지금 토큰을 **출력만** 한다. 17장에서 바이트코드를 만든다.

jlox 4장의 스캐너와 하는 일은 같다. 달라지는 건 **언제** 스캔하느냐와 **토큰을 어떻게 들고 있느냐**다.

## 1. 입구: main.c (16.1)

### 두 가지 실행 방법

```c
int main(int argc, const char *argv[]) {
    initVM();
    if (argc == 1) {
        repl();                 // 인자 없음: 한 줄씩 입력받기
    } else if (argc == 2) {
        runFile(argv[1]);       // 인자 하나: 파일 실행
    } else {
        fprintf(stderr, "Usage: clox [path]\n");
        exit(64);
    }
    freeVM();
    return 0;
}
```

jlox의 `main`과 같은 구조다. `argc`는 프로그램 이름까지 센다. 그래서 인자가 없으면 1이다.

### repl

```c
char line[1024];
for (;;) {
    printf("> ");
    if (!fgets(line, sizeof(line), stdin)) {   // Ctrl+Z / Ctrl+D면 NULL
        printf("\n");
        break;
    }
    interpret(line);
}
```

- 한 줄 최대 1024글자. 책도 "진짜 언어라면 이러면 안 된다"고 인정한다. 지금은 단순하게 간다.
- `fgets`는 줄 끝의 `\n`까지 `line`에 담는다. 스캐너가 그 `\n`을 보고 줄 번호를 올린다.

### readFile: 파일 전체를 메모리에 올리기

```c
fseek(file, 0L, SEEK_END);       // 파일 끝으로 간다
size_t fileSize = ftell(file);   // 지금 위치 = 파일 크기
rewind(file);                    // 다시 처음으로

char *buffer = (char *)malloc(fileSize + 1);   // +1은 끝의 '\0' 자리
size_t bytesRead = fread(buffer, sizeof(char), fileSize, file);
buffer[bytesRead] = '\0';
```

- 크기를 먼저 알아야 `malloc`할 수 있다. 그래서 끝까지 갔다가 돌아온다.
- **`'\0'`을 꼭 붙인다.** 스캐너는 `'\0'`을 만나면 "소스가 끝났다"고 판단한다(`isAtEnd`).
- 파일을 `"rb"`(바이너리)로 연다. 텍스트 모드는 Windows에서 `\r\n`을 바꿔서 `ftell` 크기와 읽은 바이트 수가 어긋날 수 있다.
- `buffer`는 `malloc`으로 받았다. 그래서 `runFile`이 다 쓴 뒤 `free(source)`한다.

### 종료 코드

| 코드 | 뜻 | 언제 |
|---|---|---|
| 64 | 사용법이 틀림 | 인자가 2개 이상 |
| 65 | 입력 데이터가 틀림 | 컴파일 에러 |
| 70 | 프로그램 내부 오류 | 런타임 에러 |
| 74 | 입출력 오류 | 파일을 못 열거나, 메모리가 없거나, 못 읽음 |

유닉스 `sysexits.h`의 관례를 따른 번호다. jlox와 같다.

## 2. interpret가 바뀌었다

```c
// 15장
InterpretResult interpret(Chunk *chunk);
// 16장
InterpretResult interpret(const char *source);
```

이제 VM은 Chunk가 아니라 **소스 문자열**을 받는다. 안에서 `compile(source)`를 부른다.
지금은 컴파일러가 바이트코드를 안 만들기 때문에 `run()`을 부르지 않는다.
그래서 빌드할 때 `'run' defined but not used` 경고가 나온다. 17장에서 사라진다.

## 3. 핵심: 필요할 때 하나씩 스캔한다 (16.2)

| | jlox 스캐너 | clox 스캐너 |
|---|---|---|
| 언제 스캔하나 | 시작할 때 **전부** 스캔해서 `List<Token>`에 담는다 | 컴파일러가 달라고 할 때 **하나씩** (`scanToken()`) |
| 토큰 저장 | 리스트 전체를 메모리에 들고 있다 | 한 번에 토큰 하나 정도만 있으면 된다 |
| 토큰의 글자 | `String lexeme`으로 **복사**한다 | 소스를 **가리키기만** 한다 (`start` + `length`) |

"Scanning on Demand"(필요할 때 스캔하기)라는 장 제목이 이 뜻이다.
C에는 동적 리스트가 기본으로 없다. 토큰을 전부 모아두려면 또 동적 배열을 짜야 한다.
컴파일러는 한 번에 토큰 한두 개만 보면 된다. 그래서 모아둘 필요가 없다.

## 4. Scanner와 Token 구조체

### Scanner

```c
typedef struct {
    const char *start;    // 지금 스캔 중인 토큰의 첫 글자
    const char *current;  // 다음에 읽을 글자
    int line;             // 지금 줄 번호 (에러 메시지용)
} Scanner;

Scanner scanner;          // VM처럼 전역 하나
```

```
소스:   v a r   x   =   1 . 5 ;
        ^     ^
      start  current      ← "var"를 다 읽은 순간
```

토큰 하나 = `start`부터 `current` 직전까지. 다음 토큰을 시작할 때 `start = current`로 맞춘다.
15장 VM의 `ip`와 같은 생각이다. 번호 대신 포인터로 위치를 들고 있다.

### Token

```c
typedef struct {
    TokenType type;
    const char *start;   // 소스 문자열 안의 위치
    int length;          // 몇 글자인지
    int line;
} Token;
```

**토큰은 글자를 복사하지 않는다.** 소스 문자열 안의 위치와 길이만 기억한다.

- 장점: 토큰마다 `malloc`할 필요가 없다. 해제할 것도 없다. 빠르다.
- 조건: **소스 문자열이 토큰보다 오래 살아 있어야 한다.**
  - `runFile`: 컴파일이 다 끝난 뒤에 `free(source)`한다. 안전하다.
  - `repl`: `line` 배열은 다음 `fgets`에서 덮어써진다. 그 전에 `interpret`가 끝나므로 안전하다.
- 출력할 때 `'\0'`이 없으니 `printf("%.*s", token.length, token.start)`처럼 **길이를 직접** 알려줘야 한다.

### 에러 토큰

```c
static Token errorToken(const char *message) {
    Token token;
    token.type = TOKEN_ERROR;
    token.start = message;               // 소스가 아니라 에러 메시지를 가리킨다
    token.length = (int)strlen(message);
    token.line = scanner.line;
    return token;
}
```

스캐너는 에러를 직접 출력하지 않는다. `TOKEN_ERROR` 토큰을 돌려주고, 보고는 컴파일러(17장)에게 맡긴다.
`message`는 `"Unterminated string."` 같은 문자열 리터럴이다. 리터럴은 프로그램이 끝날 때까지 살아 있다. 그래서 가리켜도 안전하다.

## 5. 도우미 함수들

| 함수 | 하는 일 | 위치를 옮기나 |
|---|---|---|
| `isAtEnd()` | 지금 글자가 `'\0'`인가 | 아니오 |
| `advance()` | 지금 글자를 돌려주고 한 칸 간다 | 예 |
| `peek()` | 지금 글자를 본다 | 아니오 |
| `peekNext()` | 다음 글자를 본다 (끝이면 `'\0'`) | 아니오 |
| `match(c)` | 지금 글자가 `c`면 먹고 `true` | 맞을 때만 |

```c
static char advance() {
    scanner.current++;
    return scanner.current[-1];   // 방금 지나온 글자
}
```

`current[-1]`은 `*(current - 1)`과 같다. 포인터에는 음수 인덱스를 써도 된다.

## 6. scanToken: 토큰 하나 만들기 (16.3)

```c
Token scanToken() {
    skipWhitespace();               // 1. 공백과 주석을 건너뛴다
    scanner.start = scanner.current;// 2. 새 토큰의 시작을 표시한다
    if (isAtEnd()) return makeToken(TOKEN_EOF);

    char c = advance();             // 3. 첫 글자로 종류를 고른다
    if (isAlpha(c)) return identifier();
    if (isDigit(c)) return number();
    switch (c) {
        case '(': return makeToken(TOKEN_LEFT_PAREN);
        // ...
        case '!': return makeToken(match('=') ? TOKEN_BANG_EQUAL : TOKEN_BANG);
        // ...
        case '"': return string();
    }
    return errorToken("Unexpected character.");
}
```

- 한 글자 토큰: 바로 `makeToken`.
- 한두 글자 토큰(`!` `!=` `=` `==` `<` `<=` `>` `>=`): `match('=')`로 다음 글자를 확인한다. 맞으면 같이 먹는다.
- 글자·숫자·따옴표로 시작하면 각자 함수로 넘긴다.
- 위 어디에도 안 맞으면 에러 토큰.

`makeToken`은 `start`, `current - start`, `line`을 토큰에 담는다. 글자는 복사하지 않는다.

## 7. 공백과 주석: skipWhitespace

```c
case ' ': case '\r': case '\t':
    advance(); break;
case '\n':
    scanner.line++;              // 줄 번호는 여기서 올린다
    advance(); break;
case '/':
    if (peekNext() == '/') {
        while (peek() != '\n' && !isAtEnd()) advance();   // 줄 끝까지 버린다
    } else {
        return;                  // '/' 하나는 나눗셈 토큰이다. 먹으면 안 된다
    }
    break;
default:
    return;
```

**왜 `peekNext()`인가.** `/` 하나는 나눗셈이다. 주석인지 확인하려면 두 글자를 봐야 한다.
`/`를 먼저 `advance()`로 먹어버리면, 나눗셈일 때 되돌릴 방법이 없다.
그래서 **먹지 않고 두 칸 앞을 엿본다.**

주석 루프는 `\n`을 먹지 않고 멈춘다. 그 `\n`은 다음 바퀴의 `case '\n'`이 먹으면서 줄 번호를 올린다.

## 8. 리터럴: 문자열과 숫자

### string

```c
while (peek() != '"' && !isAtEnd()) {
    if (peek() == '\n') scanner.line++;   // 여러 줄 문자열 허용
    advance();
}
if (isAtEnd()) return errorToken("Unterminated string.");
advance();                                // 닫는 '"'를 먹는다
return makeToken(TOKEN_STRING);
```

- 토큰에는 따옴표까지 포함된다. 출력에서 `'"hi"'`로 보이는 이유다.
- jlox는 여기서 문자열 **값**을 만들었다. clox는 만들지 않는다. 값을 만드는 건 컴파일러가 한다(19장).

### number

```c
while (isDigit(peek())) advance();
if (peek() == '.' && isDigit(peekNext())) {   // 소수점 뒤에 숫자가 있어야 소수
    advance();                                 // '.'를 먹는다
    while (isDigit(peek())) advance();
}
return makeToken(TOKEN_NUMBER);
```

- `1.5`는 숫자 하나. `1.`은 숫자 `1`과 `.` 두 토큰. `.`만 보고 먹으면 `1.foo()` 같은 메서드 호출이 깨진다.
- 여기서도 `double` 변환(`strtod`)은 하지 않는다. 컴파일러가 한다(17장).

## 9. 식별자와 키워드 (16.4)

### identifier

```c
while (isAlpha(peek()) || isDigit(peek())) advance();
return makeToken(identifierType());
```

첫 글자는 알파벳이나 `_`, 그 뒤로는 숫자도 된다. 다 읽은 다음 "이게 키워드인가?"를 `identifierType()`이 판단한다.

### 키워드 판별: 트라이(trie)

jlox는 `HashMap<String, TokenType>`에서 찾았다. clox에는 해시 테이블이 아직 없다.
대신 **첫 글자로 갈라지는 switch**를 쓴다.

```
a ─ nd                → and
c ─ lass              → class
e ─ lse               → else
f ┬ a ─ lse           → false
  ├ o ─ r             → for
  └ u ─ n             → fun
i ─ f                 → if
n ─ il                → nil
o ─ r                 → or
p ─ rint              → print
r ─ eturn             → return
s ─ uper              → super
t ┬ h ─ is            → this
  └ r ─ ue            → true
v ─ ar                → var
w ─ hile              → while
```

이 나무가 **트라이**다. 글자 하나씩 따라 내려가면서 가지를 고른다.
switch로 짜면 컴퓨터가 이걸 **상태 기계(DFA)**처럼 실행한다. 문자열 하나를 해시하는 것보다 빠르다.

- 첫 글자로 가지가 하나뿐이면(a, c, e, ...) 바로 나머지를 비교한다.
- `f`, `t`는 가지가 여러 개다. 두 번째 글자로 한 번 더 고른다.
  - 그 전에 `scanner.current - scanner.start > 1`로 **두 번째 글자가 있는지** 확인한다. 식별자가 `f` 한 글자일 수 있다.

### checkKeyword

```c
static TokenType checkKeyword(int start, int length, const char *rest, TokenType type) {
    if (scanner.current - scanner.start == start + length &&     // 1. 전체 길이가 같고
        memcmp(scanner.start + start, rest, length) == 0) {     // 2. 나머지 글자가 같으면
        return type;
    }
    return TOKEN_IDENTIFIER;
}
```

| 인자 | 뜻 | `return` 예 |
|---|---|---|
| `start` | 이미 switch로 확인한 글자 수 | `1` (`r`) |
| `length` | 남은 글자 수 | `5` |
| `rest` | 남은 글자 | `"eturn"` |

- 길이 비교가 먼저다. 그래서 `classy`나 `an`은 키워드가 안 된다.
- `memcmp`는 정확히 `length` 바이트만 비교한다. 토큰에 `'\0'`이 없어서 `strcmp`는 쓸 수 없다.
- 세 숫자(`start`, `length`, `rest`)가 서로 맞아야 한다. 하나라도 틀리면 컴파일 에러도 없이 키워드가 그냥 식별자가 된다. §11에 실제 사례가 있다.

## 10. 임시 컴파일러: 토큰 출력

```c
void compile(const char *source) {
    initScanner(source);
    int line = -1;
    for (;;) {
        Token token = scanToken();
        if (token.line != line) {
            printf("%4d ", token.line);   // 줄이 바뀌면 줄 번호
            line = token.line;
        } else {
            printf("   | ");              // 같은 줄이면 |
        }
        printf("%2d '%.*s'\n", token.type, token.length, token.start);
        if (token.type == TOKEN_EOF) break;
    }
}
```

- 14장 디스어셈블러의 줄 번호 표시와 같은 모양이다.
- `%2d`: 토큰 종류를 enum **숫자**로 찍는다. `scanner.h`의 순서대로 `TOKEN_LEFT_PAREN`이 0이다.
- `%.*s`: "문자열을 최대 N글자만 찍어라". N은 인자로 받는다. `'\0'`이 없는 토큰을 찍는 방법이다.

### 출력 읽기

`t.lox`:

```
var x = 1.5;
return true;
print "hi" // c
```

올바른 출력:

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

| 숫자 | 토큰 |
|---|---|
| 8 | `TOKEN_SEMICOLON` |
| 13 | `TOKEN_EQUAL` |
| 19 | `TOKEN_IDENTIFIER` |
| 20 | `TOKEN_STRING` |
| 21 | `TOKEN_NUMBER` |
| 31 | `TOKEN_PRINT` |
| 32 | `TOKEN_RETURN` |
| 35 | `TOKEN_TRUE` |
| 36 | `TOKEN_VAR` |
| 39 | `TOKEN_EOF` |

- 주석 `// c`는 토큰이 안 나온다. `skipWhitespace`가 버렸다.
- 파일 끝 `\n` 때문에 EOF는 4번 줄이다. EOF의 길이는 0이라 `''`로 보인다.

## 11. 막혔던 것

### 빌드 에러: 오타와 `implicit declaration`

```
scanner.c:181:9: error: implicit declaration of function 'advnace'; did you mean 'advance'?
scanner.c:180:31: error: implicit declaration of function 'isDigit'
scanner.c:185:13: error: conflicting types for 'isDigit'; have '_Bool(char)'
vm.c:100:5: error: implicit declaration of function 'comile'; did you mean 'compile'?
```

- `advnace`, `advacne`, `comile`: 오타. 컴파일러가 `did you mean`으로 정답을 알려준다.
- `isDigit`은 오타가 아니었다. **정의보다 먼저 호출**한 게 문제였다.
  - C는 파일을 위에서 아래로 한 번 읽는다. `identifier()` 안에서 `isDigit`을 만났을 때 아직 선언을 못 봤다.
  - 옛날 C는 모르는 함수를 "`int`를 돌려주는 함수"로 **멋대로 가정**했다(암묵적 선언).
  - 그 뒤에 진짜 정의 `bool isDigit(char)`가 나오니 "아까 가정한 `int()`와 다르다"고 충돌한다.
  - 해결: `isDigit` 정의를 `identifier()` 위로 올린다. 또는 파일 위쪽에 `static bool isDigit(char c);` 선언만 먼저 쓴다.
- 에러 3개처럼 보여도 원인은 하나일 수 있다. **첫 번째 에러부터** 고친다.

### `cannot open output file build/clox.exe: Permission denied`

```
ld.exe: cannot open output file build/clox.exe: Permission denied
collect2.exe: error: ld returned 1 exit status
```

`ld`, `collect2`가 나오니 링크 단계 에러다(14장 Q5). 하지만 코드 문제가 아니다.
**clox REPL이 아직 실행 중**이었다. Windows는 실행 중인 `.exe` 파일을 덮어쓰지 못하게 잠근다.
REPL을 `Ctrl+Z` → Enter(또는 터미널 닫기)로 끝내고 다시 빌드한다.

## 12. 아직 남은 버그 (지금 코드 기준)

빌드는 된다. 하지만 위 `t.lox`를 돌리면 지금 출력은 이렇다.

```
  -1 36 'var'
   | 19 'x'
   | 13 '='
   | 21 '1.5'
   |  8 ';'
   1 19 'return'
   | 19 'true'
   |  8 ';'
   2 31 'print'
   | 20 '"hi"'
   3 39 ''
== test chunk ==
0000  123 OP_CONSTANT         0 '1.2'
0002    | OP_NEGATE
0003    | OP_RETURN
```

§10의 올바른 출력과 비교하면 4군데가 다르다.

| 증상 | 원인 | 위치 |
|---|---|---|
| 줄 번호가 `-1`, `1`, `2`, `3`으로 하나씩 밀림 | `printf("%4d ", line)`: 바꾸기 **전의** `line`을 찍는다. `token.line`을 찍어야 한다 | `compiler.c` |
| `return`이 `19`(식별자) | `checkKeyword(1, 5, "etrun", ...)`: 오타. `"eturn"` | `scanner.c` `case 'r'` |
| `true`가 `19`(식별자) | `checkKeyword(2, 2, "true", ...)`: 앞 2글자 `tr`은 이미 확인했다. 남은 건 `"ue"` | `scanner.c` `case 't'` |
| 끝에 `== test chunk ==`가 나옴 | 15장 테스트용 Chunk 코드가 `freeVM()` 뒤에 남아 있다 | `main.c` `main` 끝 |

키워드 버그 2개는 **컴파일러가 못 잡는다.** 문법상 틀린 게 없어서다. 출력 숫자를 직접 봐야 찾는다.
이런 버그를 잡으려면 키워드 16개를 전부 넣은 테스트 파일을 하나 만들어두면 좋다.

## 13. 확인 질문

내 말로 답한다. 답이 안 써지면 그 자리를 표시해둔다.

### Q1. jlox는 소스를 한 번에 전부 스캔했다. clox는 왜 하나씩 스캔하는가?
> (답:)

### Q2. Token이 글자를 복사하지 않고 `start`와 `length`만 들고 있다. 이게 안전하려면 무엇이 보장돼야 하는가? REPL에서는 어떻게 보장되는가?
> (답:)

### Q3. `readFile`에서 `malloc(fileSize + 1)`의 `+1`은 왜 필요한가? 없으면 스캐너의 어느 함수가 문제를 일으키는가?
> (답:)

### Q4. `skipWhitespace`에서 `/`를 만났을 때 `advance()` 대신 `peekNext()`를 쓰는 이유는?
> (답:)

### Q5. `1.`을 숫자 하나로 스캔하지 않는 이유는?
> (답:)

### Q6. 키워드를 해시 테이블이 아니라 switch(트라이)로 판별하면 무엇이 좋은가?
> (답:)

### Q7. `checkKeyword`에서 길이를 먼저 비교하지 않으면 어떤 식별자가 키워드로 잘못 인식되는가? 예를 하나 들어라.
> (답:)

### Q8. 스캐너는 에러를 직접 출력하지 않고 `TOKEN_ERROR`를 돌려준다. 왜 그렇게 나누는가?
> (답:)

### Q9. `implicit declaration of function 'isDigit'`은 오타가 아니었다. 무엇이 원인이었고, C는 왜 이걸 에러로 보는가?
> (답:)
