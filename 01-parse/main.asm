default rel

section .data
    number db "0099", 0
    buffer times 20 db 0

section .text
    global _start

; parse: rsi = адрес на текст, завършващ с нулев байт
; резултат: rbx = числова стойност
parse:
    xor rbx, rbx                ; резултат = 0
.loop:
    movzx rax, byte [rsi]       ; прочитаме един символ
    test al, al                 ; нулев байт -> край
    jz .done
    sub rax, '0'                ; ASCII -> цифра
    imul rbx, rbx, 10           ; резултат *= 10
    add rbx, rax                ; резултат += цифра
    inc rsi
    jmp .loop
.done:
    ret

; print: отпечатва числото от rbx в десетична система
print:
    lea rdi, [buffer + 20]      ; пишем отзад напред
    mov rax, rbx
    mov rcx, 10
.digits:
    xor rdx, rdx
    div rcx                     ; rax = частно, rdx = остатък
    add dl, '0'
    dec rdi
    mov [rdi], dl
    test rax, rax
    jnz .digits

    lea rdx, [buffer + 20]
    sub rdx, rdi                ; дължина
    mov rsi, rdi                ; адрес
    mov rax, 1                  ; sys_write
    mov rdi, 1                  ; stdout
    syscall
    ret

_start:
    mov rsi, number
    call parse

    inc rbx                     ; добавяме 1 към полученото число

    call print

    mov rax, 60
    mov rdi, 0
    syscall
