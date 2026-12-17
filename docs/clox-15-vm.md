# clox 15. A Virtual Machine (15.1)

15.1(An Instruction Execution Machine)까지의 정리.

## 0. 지금 무엇을 하고 있는가

```
소스 코드 → [스캐너 16장] → [컴파일러 17장] → Chunk(바이트코드) → [VM 15장] → 결과
               (아직 없음)       (아직 없음)        14장에서 만듦       지금 여기
```

- 14장에서 만든 것: 바이트코드를 **담는 그릇**(Chunk)과 **눈으로 보는 도구**(디스어셈블러).
  바이트코드를 만들 수는 있지만 **실행은 못 한다.**
- 15장에서 만드는 것: 그 바이트코드를 **실제로 실행하는 기계**(VM).
- 컴파일러가 아직 없어서, `main.c`에서 Chunk를 손으로 만들어 VM에 넣는다.

책이 파이프라인을 **뒤에서부터** 만들고 있다. 그래서 "소스 코드는 어디 갔지?" 싶은 게 정상이다.
14장이 악보라면 15장은 그 악보를 읽고 연주하는 사람이다. 작곡가(컴파일러)는 17장에서 온다.

## 1. 핵심: 디스어셈블러와 VM은 같은 모양이다

14장의 디스어셈블러를 이미 짰다면 VM의 뼈대는 이미 아는 것이다.

| | 디스어셈블러 (`debug.c`) | VM (`vm.c`) |
|---|---|---|
| 위치 표시 | `int offset` (번호) | `uint8_t *ip` (포인터) |
| 명령어 읽기 | `chunk->code[offset]` | `READ_BYTE()` |
| 종류 고르기 | `switch (instruction)` | `switch (instruction)` |
| 각 명령어에서 하는 일 | **이름을 찍는다** | **실행한다** |
| 다음으로 | 명령어 길이만큼 offset을 옮긴다 | 읽을 때마다 ip가 옮겨진다 |
| 끝 | 배열 끝까지 | `OP_RETURN`을 만나면 |

둘 다 "바이트를 순서대로 읽고, 명령어 종류를 보고, 할 일을 한다"이다.
**차이는 할 일이 "출력"이냐 "실행"이냐뿐이다.**

## 2. VM 구조체

```c
typedef struct {
    Chunk *chunk;   // 실행할 바이트코드
    uint8_t *ip;    // instruction pointer: 다음에 읽을 바이트의 주소
} VM;

VM vm;              // 전역 변수 하나
```

### ip (instruction pointer)

- **다음에 실행할** 바이트를 가리킨다. "지금 실행 중인" 바이트가 아니다.
- 실제 CPU에도 같은 레지스터가 있다(x86의 `rip` 등). 이름도 거기서 왔다.

**왜 번호(`int`)가 아니라 포인터인가.**
번호를 쓰면 매번 `chunk->code[index]`로 "배열 시작 주소 + index"를 계산해야 한다.
포인터는 이미 그 주소다. `*ip`로 바로 읽는다. VM은 명령어마다 이걸 하니까,
작은 차이가 쌓이면 크다.

### 왜 vm이 전역 변수인가

원래라면 `VM*`를 함수마다 인자로 넘기는 게 깔끔하다. 책은 코드를 짧게 하려고 전역 하나로 간다.
VM이 프로그램에 하나뿐이라서 지금은 문제가 없다. 책도 이게 좋은 설계는 아니라고 인정한다.

### initVM / freeVM

지금은 비어 있다. 15.2에서 스택을 넣으면 `initVM`이 스택을 초기화한다.
나중에 VM이 메모리를 들고 있게 되면 `freeVM`이 해제한다. 자리만 먼저 만들어두는 것이다.

## 3. interpret: 실행 시작

```c
typedef enum {
    INTERPRET_OK,
    INTERPRET_COMPILE_ERROR,
    INTERPRET_RUNTIME_ERROR
} InterpretResult;

InterpretResult interpret(Chunk *chunk) {
    vm.chunk = chunk;
    vm.ip = vm.chunk->code;   // 맨 첫 바이트를 가리킨다
    return run();
}
```

- VM에 Chunk를 넘기고, ip를 맨 앞에 두고, `run()`을 시작한다.
- 결과로 성공 / 컴파일 에러 / 런타임 에러를 돌려준다. 나중에 이 값으로 프로그램 종료 코드를 정한다.
  지금은 컴파일러가 없어서 `INTERPRET_OK`만 나온다.

## 4. run: VM의 심장

```c
static InterpretResult run() {
#define READ_BYTE() (*vm.ip++)
#define READ_CONSTANT() (vm.chunk->constants.values[READ_BYTE()])

    for (;;) {
        uint8_t instruction;
        switch (instruction = READ_BYTE()) {
            case OP_CONSTANT: {
                Value constant = READ_CONSTANT();
                printValue(constant);
                printf("\n");
                break;
            }
            case OP_RETURN: {
                return INTERPRET_OK;
            }
        }
    }

#undef READ_BYTE
#undef READ_CONSTANT
}
```

무한 루프 안에서 3단계를 계속 반복한다. CPU도 똑같이 동작한다.

1. **읽기(fetch)**: `READ_BYTE()`로 opcode 1바이트를 읽는다.
2. **해석(decode)**: `switch`로 무슨 명령어인지 고른다. 이걸 **dispatch**라고 부른다.
3. **실행(execute)**: 그 명령어가 할 일을 한다.

### READ_BYTE: `*vm.ip++`

"ip가 가리키는 바이트를 읽고, ip를 한 칸 옮긴다." 두 가지를 한 번에 한다.
읽을 때마다 자동으로 앞으로 가니까, 명령어 길이만큼 따로 옮길 필요가 없다.
피연산자가 있는 명령어는 `READ_BYTE()`를 한 번 더 부르면 그만큼 더 간다.

### READ_CONSTANT

`READ_BYTE()`로 피연산자(상수 번호)를 읽고, 상수 풀에서 그 번호의 값을 꺼낸다.

### 왜 매크로를 run 안에서 정의하고 #undef 하는가

이 매크로들은 `run()` 안에서만 의미가 있다. 끝에서 `#undef`로 지워서
다른 코드에서 실수로 쓰지 못하게 한다. 이름의 유효 범위를 좁히는 것이다.

### OP_CONSTANT에서 값을 왜 찍는가

**임시 코드다.** 원래 OP_CONSTANT는 "값을 어딘가에 올려두는" 명령어다.
그런데 그 "어딘가"(스택)는 15.2에서 만든다. 그 전까지는 값이 제대로 읽히는지 보려고 그냥 출력한다.

### 따라가 보기

Chunk가 이렇다고 하자. 상수 풀: `[1.2]`

```
code:  [OP_CONSTANT][0][OP_RETURN]
index:      0        1      2
```

| 단계 | ip 위치 | 하는 일 |
|---|---|---|
| 시작 | 0 | `interpret`가 ip를 맨 앞에 둔다 |
| READ_BYTE | 0 → 1 | `OP_CONSTANT`를 읽는다 |
| READ_CONSTANT | 1 → 2 | 번호 `0`을 읽고, 상수 풀 0번 `1.2`를 꺼낸다. 출력: `1.2` |
| READ_BYTE | 2 → 3 | `OP_RETURN`을 읽는다 |
| return | | `INTERPRET_OK`로 끝난다 |

### switch가 느리지 않은가

명령어마다 switch를 거치는 이 부분이 VM에서 제일 많이 실행되는 코드다.
더 빠른 방법(jump table, computed goto, direct threaded code)이 있지만 C 표준이 아니거나 복잡하다.
책은 표준 C인 switch로 간다.

## 5. 실행 추적 (15.1.2)

VM이 무엇을 하고 있는지 눈으로 보고 싶다. `common.h`에 플래그를 둔다.

```c
#define DEBUG_TRACE_EXECUTION
```

그리고 `run()` 루프 맨 앞에 넣는다.

```c
#ifdef DEBUG_TRACE_EXECUTION
    disassembleInstruction(vm.chunk, (int)(vm.ip - vm.chunk->code));
#endif
```

- 명령어를 실행하기 **전에** 그 명령어를 디스어셈블해서 찍는다. 14장 도구를 그대로 재사용한다.
- `vm.ip - vm.chunk->code`: 포인터끼리 빼면 **둘 사이의 칸 수**가 나온다. ip(포인터)를 offset(번호)으로 바꾸는 방법이다.
- `#ifdef`라서 플래그를 지우면 이 코드는 아예 컴파일되지 않는다. 디버깅용 출력이 실제 실행 속도를 깎지 않는다.

## 6. main.c

```c
initVM();
// ... Chunk를 손으로 만든다 ...
disassembleChunk(&chunk, "test chunk");   // 14장: 보기
interpret(&chunk);                        // 15장: 실행
freeVM();
freeChunk(&chunk);
```

## 7. 확인 질문

내 말로 답한다. 답이 안 써지면 그 자리를 표시해둔다.

### Q1. 디스어셈블러와 VM의 `run()`은 무엇이 같고 무엇이 다른가?
> (답:)

### Q2. ip는 "지금 실행 중인 명령어"를 가리키는가, "다음 명령어"를 가리키는가? 왜 그런가?
> (답:)

### Q3. ip를 `int` 번호가 아니라 포인터로 두는 이유는?
> (답:)

### Q4. 지금 OP_CONSTANT가 값을 출력하는 건 왜 임시 코드인가? 원래는 무엇을 해야 하는가?
> (답:)

### Q5. `vm.ip - vm.chunk->code`는 무엇을 계산하는가?
> (답:)
