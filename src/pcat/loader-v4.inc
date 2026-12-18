; PM16 0400h. Keep the directory between the selector window and the XMS
; state. The protected service stack doubles as a 4 KiB DOS read buffer
; until the first transition to protected mode.
%define V4_BUFFER 0xc000
%define V4_CHUNK 4096
%define XMS_HANDLE 0x950c
%define XMS_BASE 0x9516
%define XMS_PARAGRAPHS 0x952e
%define XMS_ENTRY 0x9540
%define HEAP_CODE_BANKS 0x95ae

v4_banks: dw 0
v4_xms_live: db 0
align 2
v4_move:
    dd 0                        ; byte count, rounded up to an even number
    dw 0, V4_BUFFER, 0           ; conventional source handle, offset, segment
    dw 0, 0, 0                   ; destination handle, offset, bank

; Validate the complete directory before allocating any client storage.
; The low selectors have the v2 medium or large layout. Each additional
; record must describe the next code selector starting at 0800h.
load_v4:
    mov ax, [HEADER + 18]
    or ax, [HEADER + 24]
    or ax, [HEADER + 26]
    or ax, [HEADER + 28]
    or ax, [HEADER + 30]
    jnz bad_format
    mov ax, [HEADER + 16]
    mov dx, [HEADER + 14]
    test ax, 1
    jnz bad_format
    test dx, 1
    jnz bad_format
    cmp dx, 512
    jb bad_format
    sub ax, dx
    jbe bad_format
    mov [stack_floor], ax

    mov bx, 1
    mov bp, medium_records
    cmp word [HEADER + 8], 2
    je .model
    cmp word [HEADER + 8], 4
    jne bad_format
    mov bx, 4
    mov bp, large_records
    mov word [MB + 46], 0x60
.model:
    mov ax, [HEADER + 10]
    sub ax, bx
    jc bad_format
    cmp ax, 2
    jb bad_format
    cmp ax, 32
    ja bad_format
    mov [v4_banks], ax
    mov ax, [HEADER + 10]
    imul cx, ax, 24
    mov ax, cx
    add ax, 32
    cmp ax, [HEADER + 6]
    jne bad_format
    mov [total_low], ax
    mov word [total_high], 0
    mov dx, v4_table
    push bx
    mov bx, [file_handle]
    call read_exact
    pop bx
    mov cx, [HEADER + 10]
    mov si, v4_table
    mov di, 0x38
.record:
    cmp [si], di
    jne bad_format
    mov dx, 1
    cmp di, 0x800
    jae .kind
    mov dx, [ds:bp + 2]
    add bp, 4
.kind:
    cmp [si + 2], dx
    jne bad_format
    xor ax, ax
    cmp di, 0x40
    jne .start
    mov ax, 0x100
.start:
    cmp [si + 4], ax
    jne bad_format
    cmp word [si + 6], 1
    jne bad_format
    cmp word [si + 18], 1
    jne bad_format
    ; The initialized length and zero tail must each fit in a word.
    ; Backing is exactly 0001:0000h and the last dword is reserved.
    mov ax, [si + 10]
    or ax, [si + 14]
    or ax, [si + 16]
    or ax, [si + 20]
    or ax, [si + 22]
    jnz bad_format
    mov ax, [si + 8]
    cmp dx, 3
    jne .payload
    or ax, [si + 12]
    jnz bad_format
    jmp .next
.payload:
    test ax, ax
    jz bad_format
    add [total_low], ax
    adc word [total_high], 0
    cmp dx, 1
    jne .data
    cmp word [si + 12], 0
    jne bad_format
.data:
    add ax, [si + 4]
    jc bad_format
    add ax, [si + 12]
    jc bad_format
    cmp ax, 0xff00
    ja bad_format
    cmp di, [MB + 46]
    jne .next
    cmp ax, [stack_floor]
    ja bad_format
.next:
    add si, 24
    cmp di, 0x48
    jne .large_end
    cmp bx, 1
    je .extra
.large_end:
    cmp di, 0x60
    jne .advance
.extra:
    mov di, 0x7f8
.advance:
    add di, 8
    dec cx
    jnz .record
    mov ax, [HEADER + 12]
    cmp ax, [v4_table + 8]
    jae bad_format
    mov ax, [total_low]
    cmp ax, [HEADER + 20]
    jne bad_format
    mov ax, [total_high]
    cmp ax, [HEADER + 22]
    jne bad_format
    shl bx, 12
    call client_allocate
    ret

; The XMS manager has locked the largest addressable block and enabled A20.
; Use a 64 KiB stride per bank and leave the remaining paragraphs to C.
prepare_heap:
    call 0x2003
    test ax, ax
    jnz .done
    cmp word [v4_banks], 0
    je .done
    call stage_v4
    xor ax, ax
.done:
    ret

stage_v4:
    mov byte [v4_xms_live], 1
    mov ax, [v4_banks]
    mov dx, ax
    shr dx, 4
    shl ax, 12
    cmp dx, [XMS_PARAGRAPHS + 2]
    ja .xms_failed
    jb .capacity
    cmp ax, [XMS_PARAGRAPHS]
    jae .xms_failed
.capacity:
    mov [v4_move + 8], cs
    mov ax, [XMS_HANDLE]
    mov [v4_move + 10], ax
    mov ax, [client_block_token]
    mov [next_segment], ax
    mov si, v4_table
    mov bp, [HEADER + 10]
.load:
    cmp word [si + 2], 1
    jne .data
    call v4_load_code
    inc word [v4_move + 14]
    jmp .next
.data:
    mov es, [next_segment]
    xor di, di
    mov ax, 0xa5a5
    mov cx, 0x8000
    rep stosw
    mov dx, [si + 4]
    mov cx, [si + 8]
    mov bx, [file_handle]
    push ds
    push es
    pop ds
    call read_exact
    pop ds
    mov di, [si + 4]
    add di, [si + 8]
    mov cx, [si + 12]
    xor ax, ax
    rep stosb
    add word [next_segment], 0x1000
.next:
    add si, 24
    dec bp
    jnz .load
    mov bx, [file_handle]
    mov dx, V4_BUFFER
    mov cx, 1
    mov ah, 0x3f
    int 0x21
    jc read_failed
    test ax, ax
    jnz bad_format
    call close_file
    ; Nothing can refer to an incomplete image. Install the exact limits
    ; and access rights only once every byte and the final EOF are known.
    push cs
    pop es
    mov ax, [v4_banks]
    mov [HEAP_CODE_BANKS], ax
    mov bx, [client_block_token]
    mov bp, [XMS_BASE + 2]
    mov si, v4_table
    mov cx, [HEADER + 10]
.publish:
    mov di, [si]
    add di, gdt
    mov ax, [si + 8]
    dec ax
    cmp word [si + 2], 1
    jne .data_descriptor
    mov [di], ax
    mov ax, [XMS_BASE]
    mov [di + 2], ax
    mov ax, bp
    mov [di + 4], al
    inc bp
    mov byte [di + 5], 0x9a
    jmp .published
.data_descriptor:
    add ax, [si + 4]
    add ax, [si + 12]
    mov dx, [si]
    cmp dx, [MB + 46]
    jne .limit
    mov ax, [HEADER + 16]
    dec ax
.limit:
    mov [di], ax
    mov ax, bx
    call client_base
    add bx, 0x1000
    mov byte [di + 5], 0x92
.published:
    add si, 24
    loop .publish
    mov ax, [HEADER + 12]
    mov [MB + 42], ax
    mov ax, [HEADER + 16]
    mov [MB + 44], ax
    ret
.xms_failed:
    mov al, 74
    jmp load_failure

v4_load_code:
    xor di, di
.chunk:
    mov cx, [si + 8]
    sub cx, di
    jz .done
    cmp cx, V4_CHUNK
    jbe .read
    mov cx, V4_CHUNK
.read:
    mov bx, [file_handle]
    mov dx, V4_BUFFER
    call read_exact
    mov [v4_move + 12], di
    add di, cx
    test cx, 1
    jz .move
    ; XMS moves are even. Pad the last byte outside the code limit.
    mov bx, cx
    mov byte [V4_BUFFER + bx], 0
    inc cx
.move:
    mov [v4_move], cx
    pushf
    pusha
    push ds
    push es
    mov si, v4_move
    mov ax, 0x0b00
    call far [XMS_ENTRY]
    pop es
    pop ds
    cmp ax, 1
    popa
    jne stage_v4.xms_failed
    popf
    jmp .chunk
.done:
    ret
