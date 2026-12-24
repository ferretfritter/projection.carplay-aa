@ CarPlay Scale, libCarPlayCore: entry of the code that describes the screen in /info. Reached by a b.w in place of
@ "bl AirPlayCopyServerInfo" in _requestProcessInfo (args untouched). Stub as in cp-climate's seg.S (GPL-3.0-or-later).
    .syntax unified
    .thumb
    .section .text.cave, "ax"
    .global entry
    .thumb_func
entry:
    push {r4, r5}
    adr.w r12, table
    ldr r3, [r12]
    add r3, r12
    blx r3                    @ the stock AirPlayCopyServerInfo
    mov r4, r0
    cbz r0, 1f
    bl screen_info            @ r0 = the /info dictionary
1:  mov r0, r4
    pop {r4, r5}
    adr.w r12, table
    ldr r3, [r12, #4]
    add r3, r12
    bx r3                     @ back after the site

    .global sys3
    .thumb_func
sys3:                         @ long sys3(nr, a, b, c)
    push {r7, lr}
    mov r7, r0
    mov r0, r1
    mov r1, r2
    mov r2, r3
    svc #0
    pop {r7, pc}

    .p2align 2
    .global table
table:
    .space 22 * 4             @ word i = target - table, filled by livepatch_screen.c
    .asciz "cpscreen1"
    .p2align 2
