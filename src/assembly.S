.text

.globl hpde_lfence
.type hpde_lfence, @function
hpde_lfence:
    lfence
    ret

.globl hpde_sfence
.type hpde_sfence, @function
hpde_sfence:
    sfence
    ret

.globl hpde_mfence
.type hpde_mfence, @function
hpde_mfence:
    mfence
    ret

.globl hpde_rdtsc
.type hpde_rdtsc, @function
hpde_rdtsc:
    rdtsc
    shl $32, %rdx
    or %rdx, %rax
    ret

.globl hpde_cmpxchg64
.type hpde_cmpxchg64, @function
hpde_cmpxchg64:
    mov %rsi, %rax
    lock cmpxchg %rdx, (%rdi)
    sete %al
    movzb %al, %eax
    ret
