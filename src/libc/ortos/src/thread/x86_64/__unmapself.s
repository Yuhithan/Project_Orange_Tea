.text
.global __unmapself
.type __unmapself,@function
__unmapself:
    mov $0x1004,%eax
    int $0x80
    xor %edi,%edi
    mov $1,%eax
    int $0x80
1:
    pause
    jmp 1b

.section .note.GNU-stack,"",@progbits
