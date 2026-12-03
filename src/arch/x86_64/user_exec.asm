bits 64

section .text

global x86_64_user_enter
global x86_64_user_leave
global x86_64_user_syscall_entry
extern elf_exec_syscall_dispatch

x86_64_user_enter:
    push rbx
    push rbp
    push r12
    push r13
    push r14
    push r15

    mov [user_saved_kernel_rsp], rsp
    mov rax, cr3
    mov [user_saved_kernel_cr3], rax
    pushfq
    pop rax
    mov [user_saved_kernel_rflags], rax
    cli
    fxsave64 [rel kernel_fpu_state]
    fninit
    ldmxcsr [rel user_default_mxcsr]

    mov cr3, rdx
    mov ax, 0x1B
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax

    push qword 0x1B
    push rsi
    push qword 0x202
    push qword 0x23
    push rdi
    iretq

x86_64_user_leave:
    mov [user_exit_status], edi
    mov rax, [user_saved_kernel_cr3]
    mov cr3, rax
    fxrstor64 [rel kernel_fpu_state]
    mov rsp, [user_saved_kernel_rsp]

    pop r15
    pop r14
    pop r13
    pop r12
    pop rbp
    pop rbx

    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax
    mov eax, [user_exit_status]
    push qword [user_saved_kernel_rflags]
    popfq
    ret

x86_64_user_syscall_entry:
    push rax
    push rbx
    push rcx
    push rdx
    push rsi
    push rdi
    push rbp
    push r8
    push r9
    push r10
    push r11
    push r12
    push r13
    push r14
    push r15

    mov rdi, [rsp + 112]
    mov rsi, [rsp + 72]
    mov rdx, [rsp + 80]
    mov rcx, [rsp + 88]
    mov r8, [rsp + 40]
    mov r9, [rsp + 56]
    mov rax, [rsp + 48]
    sub rsp, 16
    mov [rsp], rax
    fxsave64 [rel user_fpu_state]
    cld
    call elf_exec_syscall_dispatch
    fxrstor64 [rel user_fpu_state]
    add rsp, 16
    mov [rsp + 112], rax

    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    pop r10
    pop r9
    pop r8
    pop rbp
    pop rdi
    pop rsi
    pop rdx
    pop rcx
    pop rbx
    pop rax
    iretq

section .bss
align 16
global user_fpu_state
user_fpu_state: resb 512
align 16
kernel_fpu_state: resb 512
align 8
user_saved_kernel_rsp: resq 1
user_saved_kernel_cr3: resq 1
user_saved_kernel_rflags: resq 1
user_exit_status: resd 1

section .rodata
align 4
user_default_mxcsr: dd 0x1F80

section .note.GNU-stack noalloc noexec nowrite progbits
