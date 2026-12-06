bits 64

section .text

global x86_64_syscall_entry
extern elf_exec_diet_syscall_dispatch
extern user_fpu_state

x86_64_syscall_entry:
    mov [rel syscall_user_rsp], rsp
    lea rsp, [rel syscall_stack_top]

    push rcx
    push r11
    push rdi
    push rsi
    push rdx
    push r10
    push r8
    push r9
    push rax
    sub rsp, 8

    mov rdi, [rsp + 8]
    mov rsi, [rsp + 56]
    mov rdx, [rsp + 48]
    mov rcx, [rsp + 40]
    mov r8, [rsp + 32]
    mov r9, [rsp + 24]
    sub rsp, 16
    mov rax, [rsp + 32]
    mov [rsp], rax

    fxsave64 [rel user_fpu_state]
    cld
    call elf_exec_diet_syscall_dispatch
    fxrstor64 [rel user_fpu_state]

    add rsp, 16
    add rsp, 8
    add rsp, 8
    pop r9
    pop r8
    pop r10
    pop rdx
    pop rsi
    pop rdi
    pop r11
    pop rcx

    mov rsp, [rel syscall_user_rsp]
    o64 sysret

section .bss
align 16
syscall_stack:
    resb 16384
syscall_stack_top:
syscall_user_rsp:
    resq 1

section .note.GNU-stack noalloc noexec nowrite progbits