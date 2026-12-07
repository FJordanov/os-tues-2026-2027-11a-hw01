default rel

section .data
    number db "0099", 0
    buffer times 20 db 0

section .text
    global _start

parse:
    xor rbx, rbx

parse_loop:
    movzx rax, byte [rsi]
    test rax, rax
    jz parse_done

    sub rax, '0'
    imul rbx, rbx, 10
    add rbx, rax
    inc rsi
    jmp parse_loop

parse_done:
    ret

print:
    mov rax, rbx
    mov rcx, 10
    lea rsi, [buffer + 20]
    mov byte [rsi - 1], 0

print_loop:
    xor rdx, rdx
    div rcx
    dec rsi
    add dl, '0'
    mov [rsi], dl
    test rax, rax
    jnz print_loop

    lea rdx, [buffer + 20]
    sub rdx, rsi
    mov rax, 1
    mov rdi, 1
    syscall
    ret

_start:
    mov rsi, number
    call parse

    inc rbx
    call print

    mov rax, 60
    mov rdi, 0
    syscall
