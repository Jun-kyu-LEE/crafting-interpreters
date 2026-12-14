#include <stdlib.h>

#include "memory.h"

void *reallocate(void *pointer, size_t oldSize, size_t newSize)
{
    if (newSize == 0) // 말그대로 할당 해제하는거야
    {
        free(pointer);
        return NULL;
    }

    void *result = realloc(pointer, newSize); // 기존 내용은 유지하면서 크기를 늘리거나 줄인다,늘릴 공간이 있으면 알아서 할당 없으면 해제하고 새로운주소에 주소 할당

    if (result == NULL)
    {
        exit(1);
    }
    return result;
}