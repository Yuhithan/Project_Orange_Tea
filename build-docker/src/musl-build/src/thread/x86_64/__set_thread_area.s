.text
.global __set_thread_area
.hidden __set_thread_area
.type __set_thread_area,@function
__set_thread_area:
    mov $0x1009,%eax
    int $0x80
    ret

.section .note.GNU-stack,"",@progbits
