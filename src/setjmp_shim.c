/* 与 UCRT 对齐的 _setjmp 兼容符号。
 *
 * 背景：D:\toolchains\sfml-ucrt\lib\libfreetype.a 是针对 msvcrt 编译的预编译库，
 * 其中部分目标文件（sfnt.c / smooth.c）引用了符号 _setjmp；而 MinGW-w64 的 UCRT
 * 版本只提供 __intrinsic_setjmp / __intrinsic_setjmpex（UCRT 下 _setjmp 是宏）。
 *
 * 直接把 libmsvcrt-os.a 链进来虽然能"补齐"该符号，但会让 msvcrt 与 UCRT 两套运行时
 * 混在一起，实测会导致堆损坏（0xC0000374，写文件时直接崩溃）。因此这里补一个
 * 名为 _setjmp 的符号，内部调用 UCRT 自己的 __intrinsic_setjmpex，
 * 保证 setjmp / longjmp 全程使用同一套运行时；x64 下二者 jmp_buf 布局一致。
 */

#include <setjmp.h>

extern int __cdecl __intrinsic_setjmpex(jmp_buf _Buf, void *_Ctx);

int shim_setjmp(jmp_buf env) __asm__("_setjmp");
int shim_setjmp(jmp_buf env) __attribute__((returns_twice));

int shim_setjmp(jmp_buf env)
{
    return __intrinsic_setjmpex(env, 0);
}
