#include <stdio.h>

#include "value.h"
#include "memory.h"

void initValueArray(ValueArray *array)
{
    array->capacity = 0;
    array->count = 0;
    array->values = NULL;
}

void writeValueArray(ValueArray *array, Value value)
{
    if (array->capacity < array->count + 1)
    {
        int oldCapacity = array->capacity;                                              // 과거 용량 저장
        array->capacity = GROW_CAPACITY(oldCapacity);                                   // 용량 2배만들기
        array->values = GROW_ARRAY(Value, array->values, oldCapacity, array->capacity); // 기존값 저장+새로운 용량을 가진 주소 할당
    }

    array->values[array->count] = value;
    array->count++;
}

void freeValueArray(ValueArray *array)
{
    FREE_ARRAY(Value, array->values, array->capacity);
    initValueArray(array);
}

void printValue(Value value)
{
    printf("%g", value);
}