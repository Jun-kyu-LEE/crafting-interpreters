# clox 14. Chunks of Bytecode (14.1 ~ 14.6)

14장 전체 정리. 이 시점의 clox에는 **바이트코드를 담는 그릇**(상수와 줄 번호 포함)과
**그 그릇을 사람이 읽을 수 있게 찍어주는 도구**만 있다. 아직 실행하는 VM은 없다(15장).

```
== test chunk ==
0000  123 OP_CONSTANT         0 '1.2'
0002    | OP_RETURN
```

`Ctrl+Shift+B`로 빌드 + 실행하면 이 출력이 나온다.
14.4까지는 `0000 OP_RETURN` 한 줄뿐이었다.

## 1. 왜 바이트코드인가 (14.1)

jlox는 이미 동작한다. 그런데 왜 같은 언어를 C로 다시, 그것도 다른 방식으로 만드는가.
선택지는 세 개였다.

| 방식 | 장점 | 문제 |
|---|---|---|
| AST 순회 (jlox) | 만들기 쉽다 | **느리다.** 메모리를 비효율적으로 쓴다 |
| 기계어로 컴파일 | 가장 빠르다 | 어렵다. CPU 아키텍처마다 따로 만들어야 한다 |
| **바이트코드** | 둘 사이의 타협 | VM이 명령어를 흉내내는 비용만큼 기계어보다 느리다 |

### AST 순회는 왜 느린가

`00-overview.md`의 Q4("Tree-walking interpreter는 왜 느린가?")에 대한 답이 여기 있다.

- AST 노드 하나하나가 **따로 할당된 객체**다. 노드끼리는 포인터로 연결된다.
- 그래서 노드들이 메모리 여기저기에 흩어진다.
- CPU는 메모리를 캐시 라인 단위로 미리 읽어온다. 다음에 쓸 데이터가 바로 옆에
  있어야 캐시가 효과를 본다. 흩어진 노드를 따라가면 매번 캐시를 놓친다(cache miss).
- 노드마다 객체 헤더, 자식 포인터 같은 **부가 데이터**가 붙어서 실제 정보보다 메모리를 많이 먹는다.

### 바이트코드는 왜 빠른가

- 명령어가 **바이트 배열 하나에 일렬로 촘촘히** 들어 있다.
- 순서대로 읽으니 캐시가 잘 맞는다.
- 명령어 하나가 1바이트(+피연산자)라서 작다.
- 기계어가 아니라 VM이 해석하는 명령어라서, VM만 C로 짜두면 어느 플랫폼에서나 돈다(이식성).

> 정리: **같은 정보를 트리 대신 평평한 배열로 표현**하는 것이 속도의 핵심이다.

## 2. 시작 (14.2)

`common.h`에 공통으로 쓸 표준 헤더를 모은다.

```c
#include <stdbool.h>  // bool
#include <stddef.h>   // size_t, NULL
#include <stdint.h>   // uint8_t 같은 크기가 정해진 정수 타입
```

모든 헤더는 include guard(`#ifndef clox_xxx_h`)로 감싼다.
같은 헤더가 여러 번 include되어도 한 번만 처리되게 하려는 것이다.

## 3. 명령어 덩어리: Chunk (14.3)

### OpCode

```c
typedef enum {
    OP_RETURN,
} OpCode;
```

명령어 종류(opcode)는 **1바이트**로 표현한다. 지금은 `OP_RETURN` 하나뿐이다.
"현재 함수에서 돌아간다"는 뜻이지만, 아직 함수가 없어서 실제 의미는 나중에 생긴다.

### Chunk = 동적 배열

```c
typedef struct {
    int count;      // 실제로 들어 있는 바이트 수
    int capacity;   // 할당해둔 칸 수
    uint8_t *code;  // 바이트코드 배열
} Chunk;
```

컴파일하기 전에는 명령어가 몇 개일지 모른다. 그래서 크기가 고정된 배열을 쓸 수 없고,
**꽉 차면 늘리는 동적 배열**을 직접 만든다. C에는 Java의 `ArrayList` 같은 게 없다.

`writeChunk`의 흐름:

1. `capacity < count + 1`이면 (자리가 없으면)
2. 용량을 늘린다: `GROW_CAPACITY` — 처음엔 8, 그다음부터 **2배씩**
3. `reallocate`로 배열을 새 크기로 옮긴다
4. `code[count]`에 바이트를 넣고 `count++`

**왜 1칸씩이 아니라 2배씩 늘리는가.**
늘릴 때마다 기존 내용을 복사해야 할 수 있다. 1칸씩 늘리면 바이트를 하나 넣을 때마다
전체를 복사한다. 2배씩 늘리면 복사가 점점 드물어져서, 평균을 내면 추가 한 번이
O(1)이다(분할 상환, amortized).

`freeChunk`는 메모리를 해제한 뒤 `initChunk`를 다시 불러서 Chunk를
"빈 상태"(`count = 0`, `capacity = 0`, `code = NULL`)로 되돌린다.
해제된 주소를 계속 들고 있는 상태를 남기지 않기 위해서다.

### 메모리는 전부 reallocate 하나로

할당, 해제, 크기 변경을 **함수 하나**로 처리한다.

| oldSize | newSize | 하는 일 |
|---|---|---|
| 0 | 0이 아님 | 새로 할당 |
| 0이 아님 | 0 | 해제 (`free`) |
| 0이 아님 | oldSize보다 작음 | 줄이기 |
| 0이 아님 | oldSize보다 큼 | 늘리기 |

- `newSize == 0`이면 `free` 후 `NULL`을 돌려준다.
- 나머지는 `realloc`이 처리한다. 기존 내용은 유지한다. 그 자리에서 늘릴 공간이
  없으면 새 위치에 할당하고 내용을 복사한 뒤 옛 공간을 해제한다.
- `realloc`이 `NULL`을 돌려주면(메모리 부족) `exit(1)`로 종료한다.

**왜 굳이 하나로 모으는가.**
나중에 GC를 직접 구현할 때 "지금 메모리를 얼마나 쓰고 있는지"를 알아야 한다.
모든 할당이 이 함수 하나를 거치면 여기서만 세면 된다. 지금 `oldSize`를 안 쓰는데도
인자로 받는 이유가 이것이다. (빌드할 때 나오는 `unused parameter 'oldSize'` 경고의 정체)

`GROW_ARRAY`, `FREE_ARRAY` 매크로는 `sizeof(type) * 개수`를 계산해서
`reallocate`를 부르는 편의 도구다.

## 4. 디스어셈블러 (14.4)

바이트코드는 그냥 숫자 배열이라 눈으로 볼 수 없다. **디스어셈블러**는 이걸
사람이 읽는 형태로 찍어준다. 앞으로 컴파일러가 바이트코드를 제대로 만들었는지
확인하는 도구로 계속 쓴다.

- `disassembleChunk`: 이름 헤더를 찍고, offset 0부터 끝까지 명령어를 하나씩 찍는다.
- `disassembleInstruction`: offset을 `%04d`(4자리)로 찍고, opcode에 따라 이름을 찍는다.
  모르는 opcode면 `Unknown opcode`를 찍는다.

**왜 `disassembleInstruction`이 다음 offset을 돌려주는가.**
명령어마다 길이가 다르기 때문이다. `OP_RETURN`은 1바이트지만, 14.5에서 나올
`OP_CONSTANT`는 피연산자가 붙어서 2바이트다. 그래서 반복문이 `offset++`를 하는 게
아니라, 명령어를 해석한 쪽이 "다음 명령어는 여기서 시작한다"를 알려준다.

`simpleInstruction`은 `static`이다. `debug.c` 안에서만 쓰는 함수라는 뜻이다.

## 5. 상수 (14.5)

`1.2` 같은 값을 바이트코드에 어떻게 넣을 것인가.

### Value

```c
typedef double Value;
```

지금 Lox의 값은 숫자(double) 하나뿐이다. 그런데도 `double`을 바로 쓰지 않고
`Value`라는 이름으로 감싼다.

**왜 typedef로 감싸는가.**
나중에(18장) Value는 bool, nil, 문자열까지 담는 구조체로 바뀐다.
지금부터 모든 코드가 `Value`라는 이름만 쓰면, 그때 `value.h` 한 곳만 바꾸면 된다.
`double`이라고 직접 써둔 곳이 있으면 전부 찾아 고쳐야 한다.

### 상수 풀 (constant pool)

**왜 값을 명령어 안에 직접 넣지 않는가.**
- 명령어는 바이트 단위인데 `double`은 8바이트다. 나중에 올 문자열은 길이가 제각각이다.
- 값을 명령어 사이에 끼워 넣으면 명령어 배열이 크고 들쭉날쭉해진다.

그래서 값은 **따로 모아두고**, 명령어에는 **번호만** 넣는다. JVM도 같은 방식(constant pool)을 쓴다.

```c
typedef struct {
    int capacity;
    int count;
    Value *values;
} ValueArray;
```

- Chunk 안에 `ValueArray constants`가 있다. Chunk마다 자기 상수 풀을 가진다.
- `ValueArray`도 **같은 동적 배열 패턴**이다(capacity, count, 2배씩 늘리기).
  C에는 제네릭이 없어서 타입마다 같은 코드를 다시 쓴다. `code`, `lines`, `values`로 벌써 3번째다.
- `addConstant`는 값을 넣고 그 **번호**(`count - 1`)를 돌려준다. 이 번호를 명령어에 쓴다.
- `printValue`는 `%g`로 찍는다. `1.2`는 `1.2`로, `3.0`은 `3`으로 나온다.

### OP_CONSTANT: 피연산자가 있는 명령어

```
[OP_CONSTANT][상수 번호]     <- 2바이트
     opcode    피연산자(operand)
```

`main.c`에서 이렇게 만든다.

```c
int constant = addConstant(&chunk, 1.2);   // 상수 풀에 1.2를 넣고 번호(0)를 받는다
writeChunk(&chunk, OP_CONSTANT, 123);      // opcode
writeChunk(&chunk, constant, 123);         // 피연산자 = 상수 번호
```

명령어의 형식(피연산자가 몇 바이트이고 무슨 뜻인지)은 opcode마다 정해져 있다.
이걸 아는 건 그 opcode를 처리하는 코드뿐이다. 그래서 디스어셈블러의
`constantsInstruction`이 피연산자를 읽고, 값을 찍고, `offset + 2`를 돌려준다.

**제한:** 피연산자가 1바이트라서 상수 번호는 0~255다. Chunk 하나에 상수를
**최대 256개**만 넣을 수 있다. (책의 도전 과제: 3바이트 피연산자를 쓰는 `OP_CONSTANT_LONG`)

## 6. 줄 번호 (14.6)

**왜 필요한가.**
실행 중 에러가 나면 "몇 번째 줄에서" 났는지 알려줘야 한다. 그런데 바이트코드로
바꾸는 순간 소스 코드의 줄 정보는 사라진다. 그래서 따로 기록해둔다.

```c
typedef struct {
    int count;
    int capacity;
    uint8_t *code;
    int *lines;          // 추가: code[i]가 소스 몇 번째 줄에서 왔는지
    ValueArray constants;
} Chunk;
```

- `lines`는 `code`와 **나란히 가는 배열**이다. `code[i]`의 줄 번호가 `lines[i]`다.
- 그래서 따로 count, capacity가 없다. `writeChunk`에서 `code`를 늘릴 때 같이 늘린다.
- `writeChunk`가 `line` 인자를 받는다. 지금은 컴파일러가 없어서 `main.c`에서 `123`을 직접 넣는다.
- `freeChunk`는 `code`, `lines`, `constants`를 모두 해제한다.

**단점과 그래도 괜찮은 이유.**
바이트 1개마다 `int`(4바이트)를 붙이니 메모리를 많이 쓴다. 같은 줄 번호가 계속 반복된다.
하지만 줄 번호는 **에러가 났을 때만** 읽는다. 실행 속도와 상관없다.
지금은 단순함을 택한다. (책의 도전 과제: 반복되는 줄 번호를 압축하는 run-length encoding)

### 디스어셈블러 출력 읽기

```
0000  123 OP_CONSTANT         0 '1.2'
0002    | OP_RETURN
```

| 칸 | 뜻 |
|---|---|
| `0000` | offset. 이 명령어가 code 배열의 몇 번째 바이트에서 시작하는가 |
| `123` | 소스 줄 번호. 바로 앞 명령어와 같은 줄이면 `\|`로 표시한다 |
| `OP_CONSTANT` | opcode 이름 |
| `0` | 피연산자. 상수 풀의 몇 번째 값인가 |
| `'1.2'` | 그 번호에 들어 있는 실제 값 |

offset이 `0000`에서 `0002`로 건너뛴다. `OP_CONSTANT`가 2바이트이기 때문이다.

## 7. 막혔던 것

### `undefined reference to 'initChunk'`

VS Code에서 `main.c` 하나만 컴파일하는 빌드(C/C++ Compile Run 확장의 ▷ 버튼)를
쓰면 이 에러가 난다.

```
main.c:8: undefined reference to `initChunk'
collect2.exe: error: ld returned 1 exit status
```

- **컴파일**은 `.c` 파일 하나씩 따로 한다. `main.c`는 `chunk.h`의 선언만 보고도
  컴파일이 된다. "이런 함수가 어딘가 있다"는 약속만 있으면 되기 때문이다.
- **링크**(`ld`)는 컴파일된 결과를 합치면서 그 약속의 실체를 찾는다.
  `chunk.c`를 같이 넘기지 않았으니 `initChunk`의 실제 코드가 없다.
- 해결: 모든 `.c`를 같이 넘긴다. `gcc *.c -o build/clox.exe`.
  `.vscode/tasks.json`의 `clox: build` 작업이 이렇게 한다.

> 에러 메시지가 `error:`가 아니라 `ld returned 1`로 끝나면 문법 문제가 아니라
> **링크 문제**다. 파일을 빠뜨렸는지부터 본다.

### 상수 값이 안 찍히고 `OP_CONSTANT`가 두 번 나옴

14.5를 따라 친 뒤 실행하니 이렇게 나왔다.

```
0000  123 OP_CONSTANT
0001    | OP_CONSTANT
0002    | OP_RETURN
```

- 원인: `disassembleInstruction`에서 `OP_CONSTANT`를 `simpleInstruction`으로 처리하고 있었다.
  `constantsInstruction`을 만들어 놓고 부르지 않았다.
- `simpleInstruction`은 이름만 찍고 `offset + 1`을 돌려준다. 그래서
  1. 상수 값이 안 찍혔다.
  2. 다음 바이트(피연산자 `0`)를 명령어로 읽었다. `OP_CONSTANT`의 enum 값이 0이라서
     `OP_CONSTANT`가 한 번 더 찍혔다. **Q4에서 정리한 상황 그대로다.**
- 해결: `return constantsInstruction("OP_CONSTANT", chunk, offset);`

> 컴파일러가 이미 알려주고 있었다:
> `warning: 'constantsInstruction' defined but not used [-Wunused-function]`.
> `unused parameter` 말고 다른 경고는 읽어본다. 버그를 바로 가리키는 경우가 많다.

## 8. 확인 질문

내 말로 답한다. 답이 안 써지면 그 자리를 표시해둔다.

### Q1. AST 대신 바이트 배열을 쓰면 왜 빨라지는가? "캐시"라는 단어를 써서 설명하라.
> (답:) 그전에는 모두 객체로 되어 모두 각각 참조하는 식이였지만 바이트 배열로 쓰면 뭉텅이로 들고오니까 캐시를 사용하기가 더 유용해진다.
>
> (정답:) 맞다. "뭉텅이로 들고온다"의 정확한 이름은 **캐시 라인**이다.
> CPU는 메모리를 1바이트씩 읽지 않고 주변 바이트까지 한 번에 캐시로 가져온다.
> 바이트 배열은 다음 명령어가 바로 옆에 있어서 이미 캐시에 들어와 있다.
> AST는 포인터를 따라 멀리 떨어진 노드로 가야 해서 매번 캐시를 놓친다(cache miss).
> 덤으로, 바이트코드는 객체 헤더와 포인터가 없어서 작다. 같은 캐시에 더 많이 들어간다.

### Q2. 동적 배열을 1칸씩이 아니라 2배씩 늘리는 이유는?
> (답:) 이거는 그냥 그런거 아니야? 쓸때마다 늘리면 그거 존나 많이 해야하잖아
>
> (정답:) 방향은 맞다. 빠진 핵심은 **늘리는 것 자체가 비싸다**는 점이다.
> 배열을 늘리면 `realloc`이 기존 내용을 전부 복사할 수 있다. 한 번 늘리는 비용이 O(n)이다.
> - 1칸씩 늘리면: 넣을 때마다 전체를 복사한다. n개 넣으면 총 O(n²).
> - 2배씩 늘리면: 8, 16, 32...일 때만 복사한다. 복사 총량이 n에 비례해서, 추가 한 번은 평균 O(1)이다(분할 상환).
>
> 주의: 100칸씩 **더하는** 방식도 결국 O(n²)이다. **곱해서** 늘려야 평균 O(1)이 된다.

### Q3. `reallocate`의 `oldSize`는 지금 안 쓰는데 왜 받는가?
> (답:) 나중에 가비지 컬렉터 역할을 하기위해서 적어놓는거야
>
> (정답:) 거의 맞다. 다만 `reallocate`가 GC 역할을 하는 건 아니다.
> GC는 **언제 돌지 정하려고** 지금까지 할당한 메모리 양을 알아야 한다.
> 나중에 `bytesAllocated += newSize - oldSize` 같은 계산을 하는데, 변한 크기를 구하려면 `oldSize`가 필요하다.
> 모든 할당이 `reallocate`를 거치니까 여기 한 곳에서만 세면 된다.

### Q4. `disassembleInstruction`이 `offset + 1`을 반환하는 대신 반복문에서 `offset++` 하면 나중에 무엇이 깨지는가?
> (답:) 
>
> (정답:) 14.5의 `OP_CONSTANT`는 **2바이트**다: `[opcode][상수 번호]`.
>
> ```
> offset 0: OP_CONSTANT   <- 명령어
> offset 1: 0             <- 피연산자 (상수 0번)
> offset 2: OP_RETURN     <- 명령어
> ```
>
> 반복문이 `offset++`만 하면 offset 1의 피연산자 `0`도 명령어로 읽는다.
> `OP_CONSTANT`는 enum 첫 값이라 숫자로 0이다. 그래서 피연산자가 `OP_CONSTANT`로 잘못 읽히고,
> 그 뒤로 명령어 경계가 전부 어긋난다.
> 핵심: **명령어 길이는 그 명령어를 해석하는 쪽만 안다.** 반복문은 모른다.
> 그래서 `disassembleInstruction`이 "다음 명령어는 여기서 시작한다"를 돌려준다.

### Q5. 컴파일 에러와 링크 에러는 어떻게 구분하는가?
> (답:)
>
> (정답:) C 빌드는 **컴파일 → 링크** 두 단계다. 어느 단계에서 났는지 보면 된다.
>
> | | 컴파일 에러 | 링크 에러 |
> |---|---|---|
> | 언제 | `.c` 파일 하나를 번역할 때 | 번역된 파일들을 합칠 때 |
> | 원인 | 문법·타입 문제 (세미콜론 빠짐, 선언 안 된 이름) | 정의를 못 찾음, 같은 정의가 2개 |
> | 메시지 | `main.c:8:5: error: ...` | `ld.exe: ... undefined reference to 'X'`, `collect2.exe: error: ld returned 1 exit status` |
> | 해결 | 그 줄 코드를 고친다 | 빠진 `.c` 파일이나 정의를 찾는다 |
>
> 구분법: 메시지에 **`ld`나 `collect2`**가 나오면 링크 에러다. (§7에서 겪은 게 이거다.)
> 주의: 링크 에러에도 `main.c:8` 같은 줄 번호가 나온다. 그 줄은 틀린 곳이 아니라 함수를 **부른** 곳이다.

### Q6. 상수 값(`1.2`)을 명령어 안에 직접 넣지 않고 상수 풀에 따로 두는 이유는?
> (답:)

### Q7. `OP_CONSTANT`의 피연산자가 1바이트라서 생기는 제한은?
> (답:)

### Q8. `Value`를 `double`로 바로 쓰지 않고 `typedef`로 감싼 이유는?
> (답:)

### Q9. 줄 번호를 바이트마다 저장하는 방식의 단점은? 그래도 지금 괜찮은 이유는?
> (답:)
