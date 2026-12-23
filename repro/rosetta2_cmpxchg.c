/* CMPXCHG under Rosetta 2, compared with what x86 processors do.
   Apple silicon: clang -arch x86_64 -O1 rosetta2_cmpxchg.c -o t && ./t
   x86 machine:   cc -O1 rosetta2_cmpxchg.c -o t && ./t
   Exit 0 = same as the processors tested, 1 = different. */
#include <stdint.h>
#include <stdio.h>

static int bad;
static void show(const char *what, uint64_t got, uint64_t want) {
    printf("%-46s %016llx  x86: %016llx  %s\n", what, (unsigned long long)got,
           (unsigned long long)want, got == want ? "ok" : "DIFFERENT");
    bad |= got != want;
}

int main(void) {
    uint64_t rax, rbx, mem, fl, rcx = 0x3333333300000003ULL;

    rax = 1; rbx = 2;
    __asm__ volatile("cmpxchg %%rcx, %%rbx\n\tpushfq\n\tpopq %0"
                     : "=&r"(fl), "+a"(rax), "+b"(rbx) : "c"(rcx) : "cc", "memory");
    show("1  64-bit, not equal: CF|SF", fl & 0x81, 0x81);

    rax = 1; mem = 2;
    __asm__ volatile("lock cmpxchg %%rcx, %1\n\tpushfq\n\tpopq %0"
                     : "=&r"(fl), "+m"(mem), "+a"(rax) : "c"(rcx) : "cc", "memory");
    show("1  lock, memory, not equal: CF|SF", fl & 0x81, 0x81);

    rax = 0xAAAAAAAA00000005ULL; rbx = 0xBBBBBBBB00000005ULL;
    __asm__ volatile("cmpxchg %%ecx, %%ebx" : "+a"(rax), "+b"(rbx) : "c"(rcx) : "cc");
    show("2  32-bit, equal: RAX", rax, 0xAAAAAAAA00000005ULL);

    rax = 0x1111111100000001ULL; rbx = 0x2222222200000002ULL;
    __asm__ volatile("cmpxchg %%ecx, %%ebx" : "+a"(rax), "+b"(rbx) : "c"(rcx) : "cc");
    show("3  32-bit register, not equal: destination", rbx, 0x2222222200000002ULL);
    return bad;
}
