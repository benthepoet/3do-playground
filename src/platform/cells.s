; Where a cell of a height map goes on the screen: see render3d.c, which does
; this for every cell with a picture. The compiler ran out of registers and kept
; most of it on the stack. Debug builds compare it with cells.c, which explains
; the steps.

        AREA    |C$$code|, CODE, READONLY

        EXPORT  cells_place

; int cells_place(s32 place[8], const int *sx, const int *sy, int side);
; The numbers are those of cells.h, which checks them.
cells_place
        STMFD   sp!, {r0, r4-r11, lr}
        ADD     ip, r1, r3, LSL #2
        LDMIA   r1, {r4, r5}            ; x of corners 3 and 2
        LDMIA   ip, {r6, r7}            ; 0 and 1
        ADD     ip, r2, r3, LSL #2
        LDMIA   r2, {r8, r9}            ; y of 3 and 2
        LDMIA   ip, {r10, r11}          ; 0 and 1
        SUB     r1, r5, r6              ; from corner 0 to 2: x
        SUB     r2, r9, r10             ; y
        SUB     r3, r4, r7              ; from corner 1 to 3: x
        SUB     ip, r8, r11             ; y
        MUL     lr, ip, r1
        MUL     r0, r3, r2
        SUB     lr, lr, r0              ; twice the area
        MOVS    r0, r1                  ; the longest of those four
        RSBMI   r0, r0, #0
        CMP     r2, r0
        MOVGT   r0, r2
        CMN     r0, r2
        RSBMI   r0, r2, #0
        CMP     r3, r0
        MOVGT   r0, r3
        CMN     r0, r3
        RSBMI   r0, r3, #0
        CMP     ip, r0
        MOVGT   r0, ip
        CMN     r0, ip
        RSBMI   r0, ip, #0
        CMP     lr, r0, LSL #2          ; CELL_THIN
        BLE     cell_thin
        STR     r0, [sp, #-4]!

        MOVS    r0, r1                  ; how level the first diagonal is
        RSBMI   r0, r0, #0
        MOVS    lr, r2                  ; and how upright
        RSBMI   lr, lr, #0
        CMP     r0, lr, LSL #1
        BGT     cell_first_level
        CMP     r2, #0
        ADDGT   r7, r7, #2              ; CELL_MORE
        SUBGT   r4, r4, #1              ; CELL_LESS
        SUBLT   r7, r7, #1
        ADDLT   r4, r4, #2
cell_first_level
        CMP     lr, r0, LSL #1
        BGT     cell_first_upright
        CMP     r1, #0
        ADDLT   r11, r11, #2
        SUBLT   r8, r8, #1
        SUBGT   r11, r11, #1
        ADDGT   r8, r8, #2
cell_first_upright
        MOVS    r0, r3                  ; the other diagonal
        RSBMI   r0, r0, #0
        MOVS    lr, ip
        RSBMI   lr, lr, #0
        CMP     r0, lr, LSL #1
        BGT     cell_second_level
        CMP     ip, #0
        ADDGT   r5, r5, #2
        SUBGT   r6, r6, #1
        SUBLT   r5, r5, #1
        ADDLT   r6, r6, #2
cell_second_level
        CMP     lr, r0, LSL #1
        BGT     cell_second_upright
        CMP     r3, #0
        ADDLT   r9, r9, #2
        SUBLT   r10, r10, #1
        SUBGT   r9, r9, #1
        ADDGT   r10, r10, #2
cell_second_upright

        SUB     r1, r7, r6              ; along the picture's top
        SUB     r2, r11, r10
        SUB     r3, r4, r6              ; down its left side
        SUB     ip, r8, r10
        SUB     lr, r5, r4              ; along the bottom, less the top
        SUB     lr, lr, r1
        SUB     r0, r9, r8
        SUB     r0, r0, r2
        MOV     r4, r6, LSL #16
        MOV     r5, r10, LSL #16
        MOV     r6, r1, LSL #16         ; 20 - CELL_BITS
        MOV     r7, r2, LSL #16
        MOV     r8, r3, LSL #12         ; 16 - CELL_BITS
        MOV     r9, ip, LSL #12
        MOV     r10, lr, LSL #12        ; 20 - 2 * CELL_BITS
        MOV     r11, r0, LSL #12
        LDMFD   sp!, {r0, r1}           ; the length, and place
        STMIA   r1, {r4-r11}
        LDMFD   sp!, {r4-r11, pc}

cell_thin
        MOV     r0, #0
        ADD     sp, sp, #4
        LDMFD   sp!, {r4-r11, pc}

        END
