default rel
section .text

global hpde_lfence
hpde_lfence:
    lfence
    ret

global hpde_sfence
hpde_sfence:
    sfence
    ret

global hpde_mfence
hpde_mfence:
    mfence
    ret

global hpde_rdtsc
hpde_rdtsc:
    rdtsc
    shl rdx, 32
    or rax, rdx
    ret

global hpde_cmpxchg64
hpde_cmpxchg64:
    mov rax, rdx
    lock cmpxchg [rcx], r8
    sete al
    movzx eax, al
    ret
