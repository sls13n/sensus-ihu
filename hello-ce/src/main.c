#include <stdio.h>
#include <windows.h>

int main(void)
{
    puts("Hello, world!");
    OutputDebugStringW(L"Hello, world!\r\n");
    return 0;
}
