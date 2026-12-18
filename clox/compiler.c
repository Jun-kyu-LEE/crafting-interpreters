#include <stdio.h>

#include "common.h"
#include "compiler.h"
#include "scanner.h"

// 이제 스캐너를 세팅해볼꺼야
void compile(const char *source)
{
    initScanner(source);
    // 토큰을 읽어 들이고, 구문 분석을 수행하고, 바이트코드를 생성하는 작업을 수행한다.
    int line = -1;
    for (;;)
    {
        Token token = scanToken();
        if (token.line != line)
        {
            printf("%4d ", token.line);
            line = token.line;
        }
        else
        {
            printf("   | ");
        }
        printf("%2d '%.*s'\n", token.type, token.length, token.start);

        if (token.type == TOKEN_EOF)
        {
            break;
        }
    }
}
