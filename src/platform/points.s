; The two loops that run for every point of a scene: see render3d.c. The
; compiler loads and stores one word at a time, where LDM and STM move a point.
; Debug builds compare them with points.c.

        AREA    |C$$code|, CODE, READONLY

        EXPORT  points_place
        EXPORT  points_pixels

; void points_place(s32 *to, const int *from, int count, const int by[3]);
; Move points, 1 or more, by the same vector.
points_place
        STMFD   sp!, {r4-r8, lr}
        LDMIA   r3, {r3, r4, r5}
place_next
        LDMIA   r1!, {r6, r7, r8}
        ADD     r6, r6, r3
        ADD     r7, r7, r4
        ADD     r8, r8, r5
        STMIA   r0!, {r6, r7, r8}
        SUBS    r2, r2, #1
        BNE     place_next
        LDMFD   sp!, {r4-r8, pc}

; int points_pixels(const s32 *from, int *to_x, int *to_y, int count,
;                   unsigned char *outside);
; Turn projected points into pixels, 16.16 around the middle of the screen into
; whole ones from its top left, up to the first that is behind the near plane
; or beyond the guard. Returns how many it did, with the edges of the screen
; that all of those are beyond, as OUT_ bits, from bit 8. The numbers are those
; of view.h and screen.h, which render3d.c checks.
points_pixels
        LDR     ip, [sp]
        STMFD   sp!, {r4-r8, lr}
        MOV     r8, r3                  ; left to do
        MOV     r7, #&FF                ; shared by all
pixels_next
        LDMIA   r0!, {r4, r5, r6}
        CMP     r6, #&10000             ; VIEW_NEAR
        BLT     pixels_end
        MOV     r4, r4, ASR #16
        MOV     r5, r5, ASR #16
        ADD     r6, r4, #800            ; VIEW_GUARD_PIXELS
        CMP     r6, #1600
        ADDLS   r6, r5, #800
        CMPLS   r6, #1600
        BHI     pixels_end
        ADD     r4, r4, #160            ; SCREEN_W / 2
        RSB     r5, r5, #120            ; SCREEN_H / 2
        STR     r4, [r1], #4
        STR     r5, [r2], #4
        MOV     r6, #0
        CMP     r4, #320
        BCC     pixels_across
        CMP     r4, #0
        MOVLT   r6, #1                  ; OUT_LEFT
        MOVGE   r6, #2                  ; OUT_RIGHT
pixels_across
        CMP     r5, #240
        BCC     pixels_down
        CMP     r5, #0
        ORRLT   r6, r6, #4              ; OUT_TOP
        ORRGE   r6, r6, #8              ; OUT_BOTTOM
pixels_down
        STRB    r6, [ip], #1
        AND     r7, r7, r6
        SUBS    r8, r8, #1
        BNE     pixels_next
pixels_end
        SUB     r0, r3, r8
        ORR     r0, r0, r7, LSL #8
        LDMFD   sp!, {r4-r8, pc}

        END
