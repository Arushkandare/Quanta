global _start
_start:
    mov rax, 69
    push rax
    mov rax, 1
    push rax
    mov rax, 0
    push rax
    pop rax
    test rax, rax
    jz label0
    mov rax, 1
    push rax
    pop rdi
    mov rax, 60
    syscall
    add rsp, 0
    jmp label1
label0:
    mov rax, 0
    push rax
    pop rax
    test rax, rax
    jz label2
    mov rax, 2
    push rax
    pop rdi
    mov rax, 60
    syscall
    add rsp, 0
    jmp label1
label2:
    mov rax, 3
    push rax
    pop rdi
    mov rax, 60
    syscall
    add rsp, 0
label1:
    mov rax, 60
    mov rdi, 0
    syscall
