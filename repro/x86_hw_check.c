// Runs on a real x86-64 Linux machine, no emulator involved.
// Build: gcc -O1 -mno-red-zone x86_hw_check.c -o x86_hw_check && ./x86_hw_check
// Part 1 (#1781): does a CS prefix cancel a GS override, in either order?
// Part 2 (#1783): does an unaligned movaps / movdqa fault?
#define _GNU_SOURCE
#include <setjmp.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <unistd.h>

#define ARCH_SET_GS 0x1001
static sigjmp_buf env;
static void on_segv(int s) { siglongjmp(env, s); }

int main(void) {
    char line[256], model[256] = "?";
    FILE *f = fopen("/proc/cpuinfo", "r");
    while (f && fgets(line, sizeof line, f))
        if (sscanf(line, "model name : %255[^\n]", model) == 1) break;
    printf("CPU: %s\n", model);
    struct sigaction sa = {.sa_handler = on_segv};
    sigaction(SIGSEGV, &sa, 0);
    sigaction(SIGBUS, &sa, 0);

    uint8_t *code = mmap(0, 4096, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    uint8_t *data = mmap(0, 4096, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    int bad = 0;

    // rax = 0x40 is unmapped on its own; gs:[rax] = data + 0x40 is mapped.
    if (syscall(SYS_arch_prctl, ARCH_SET_GS, data)) { perror("arch_prctl"); return 2; }
    struct { const char *name; uint8_t b[5]; int n, want_ok; } p[] = {
        {"65 2e 00 00 (GS,CS)", {0x65, 0x2e, 0x00, 0x00, 0xc3}, 5, 1},
        {"2e 65 00 00 (CS,GS)", {0x2e, 0x65, 0x00, 0x00, 0xc3}, 5, 1},
        {"65 00 00    (GS)   ", {0x65, 0x00, 0x00, 0xc3}, 4, 1},
        {"2e 00 00    (CS)   ", {0x2e, 0x00, 0x00, 0xc3}, 4, 0},
    };
    for (int i = 0; i < 4; i++) {
        memcpy(code, p[i].b, p[i].n);
        data[0x40] = 1;
        int sig = sigsetjmp(env, 1), ok = 0;
        if (!sig) {
            uint64_t rax = 0x40;
            __asm__ volatile("call *%1" : "+a"(rax) : "r"(code) : "memory", "cc");
            ok = data[0x40] == 0x41;  // 1 + al(0x40)
        }
        printf("%s -> %s\n", p[i].name, sig ? "fault" : ok ? "used GS" : "ran, GS not used");
        bad |= ok != p[i].want_ok;
    }

    struct { const char *name; uint8_t b[5]; int n, off, want_ok; } a[] = {
        {"movaps aligned  ", {0x0f, 0x28, 0x00, 0xc3}, 4, 0, 1},
        {"movaps unaligned", {0x0f, 0x28, 0x00, 0xc3}, 4, 2, 0},
        {"movdqa unaligned", {0x66, 0x0f, 0x6f, 0x00, 0xc3}, 5, 6, 0},
        {"movdqu unaligned", {0xf3, 0x0f, 0x6f, 0x00, 0xc3}, 5, 2, 1},
    };
    for (int i = 0; i < 4; i++) {
        memcpy(code, a[i].b, a[i].n);
        int sig = sigsetjmp(env, 1);
        if (!sig) {
            void *rax = data + a[i].off;
            __asm__ volatile("call *%1" : "+a"(rax) : "r"(code) : "memory", "xmm0");
        }
        printf("%s -> %s\n", a[i].name, sig ? "fault" : "ok");
        bad |= (sig == 0) != a[i].want_ok;
    }
    puts(bad ? "UNEXPECTED RESULT" : "ALL AS THE MANUALS SAY");
    return bad;
}
