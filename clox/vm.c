#include <stdio.h>

#include "common.h"
#include "vm.h"
#include "debug.h"
#include "compiler.h"

VM vm;

static void resetStack()
{
    vm.stackTop = vm.stack;
}

void initVM()
{
    resetStack();
}

void push(Value value)
{
    *vm.stackTop = value;
    vm.stackTop++;
}

Value pop()
{
    vm.stackTop--;
    return *vm.stackTop;
}

void freeVM()
{
}

static InterpretResult run()
{
#define READ_BYTE() (*vm.ip++)                                    // ip가 현재 가르키ㅡㄴ 바이트를 읽고 명령어 포인터 증가시키기
#define READ_CONSTANT() (vm.chunk->constants.values[READ_BYTE()]) // 상수 테이블에서 상수를 읽기
#define BINARY_OP(op)                                         \
    do                                                        \
    {                                                         \
        vm.stackTop[-2] = vm.stackTop[-2] op vm.stackTop[-1]; \
        vm.stackTop--;                                        \
    } while (false)

    for (;;)
    {
#ifdef DEBUG_TRACE_EXECUTION
        printf("          ");
        for (Value *slot = vm.stack; slot < vm.stackTop; slot++)
        {
            printf("[ ");
            printValue(*slot);
            printf(" ]");
        }
        printf("\n"); // 말그대로 스택 출력해주는거야 배ㅕㅇㄹ안에 있는값들
        disassembleInstruction(vm.chunk, (int)(vm.ip - vm.chunk->code));
#endif
        uint8_t instruction;
        switch (instruction = READ_BYTE())
        {
        case OP_CONSTANT:
        {
            Value constant = READ_CONSTANT(); // 여기안에 READ_BYTE()가 있어 그래서 증가가 되서 읽어오는거야
            push(constant);
            break;
        }
        case OP_ADD:
            BINARY_OP(+);
            break;
        case OP_SUBTRACT:
            BINARY_OP(-);
            break;
        case OP_MULTIPLY:
            BINARY_OP(*);
            break;
        case OP_DIVIDE:
            BINARY_OP(/);
            break;
        case OP_NEGATE:
            *(vm.stackTop - 1) = -*(vm.stackTop - 1);
            break;
        case OP_RETURN:
        {
            printValue(pop());
            printf("\n");
            return INTERPRET_OK;
        }
        }
    }

#undef READ_BYTE
#undef READ_CONSTANT
#undef BINARY_OP
} // 바이트 코드 명령어를 읽어 실행하는 일을 계속한다.

InterpretResult interpret(const char *source)
{
    compile(source);
    return INTERPRET_OK;
}