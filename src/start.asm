;
== == == == == == == == == == == == == == == == == == == == == == == == == == == == == == == == == == == == == ==
    ;
init - service entry point - flat binary at 0x400000;
== == == == == == == == == == == == == == == == == == == == == == == == == == == == == == == == == == == == == ==

    bits 64 global _start extern main

        section.text
            _start : cld

    ;
Keep the user stack pointer supplied by the kernel.call main

    ;
main() returning means the init - service is finished(either it exited; normally, or it failed and returned a negative value).We are in ring 3;
here, so the old `cli` / `hlt` parking loop was illegal :;
* `cli` only works because the kernel hands us IOPL = 3(RFLAGS 0x3202).;
* `hlt`
    requires CPL == 0 and ignores
             IOPL entirely, so it raises;
#GP(0), which the kernel treats as fatal and halts the machine.;
Park by yielding the CPU instead;
SYS_THREAD_YIELD(3)
is callable from;
user mode and stays harmless if the kernel ever returns an error.
    .hang : mov eax,
    3;
SYS_THREAD_YIELD
syscall
    jmp.hang
