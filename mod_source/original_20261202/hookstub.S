/* Trampoline hook entry + embedded game assets (MinGW/GAS, i386). */

    .text
    .globl  _DrawHook
_DrawHook:
    pushl   %ebp
    movl    %esp, %ebp
    pushal
    pushl   8(%ebp)              /* Graphics* g   */
    pushl   %ecx                 /* this          */
    call    _OnDialogDraw
    addl    $8, %esp
    popal
    movl    %ebp, %esp
    popl    %ebp
    jmp     *_g_trampoline       /* original bytes + jump back */

/* Post-hook: run the game's own Resize first, then re-pack the widgets.  */
    .globl  _ResizeHook
_ResizeHook:
    pushl   %ebp
    movl    %esp, %ebp
    pushal
    movl    %ecx, %esi           /* save this */
    pushl   20(%ebp)             /* h */
    pushl   16(%ebp)             /* w */
    pushl   12(%ebp)             /* y */
    pushl   8(%ebp)              /* x */
    movl    %esi, %ecx
    call    *_g_trampoline2      /* original Resize, its ret $0x10 pops the args */
    pushl   %esi
    call    _OnDialogResize
    addl    $4, %esp
    popal
    movl    %ebp, %esp
    popl    %ebp
    ret     $0x10                /* drop our caller's 4 args */

/* C-callable wrapper for Widget::Resize (vtable +0xa0). */
    .globl  _CallWidgetResize
_CallWidgetResize:
    pushl   %ebp
    movl    %esp, %ebp
    pushl   %esi
    movl    8(%ebp), %esi        /* widget */
    testl   %esi, %esi
    je      1f
    movl    24(%ebp), %eax
    pushl   %eax
    movl    20(%ebp), %eax
    pushl   %eax
    movl    16(%ebp), %eax
    pushl   %eax
    movl    12(%ebp), %eax
    pushl   %eax
    movl    (%esi), %eax
    movl    0xa0(%eax), %eax
    movl    %esi, %ecx
    call    *%eax
1:
    popl    %esi
    popl    %ebp
    ret

    .section .rdata,"dr"
    .p2align 4
    .globl  _g_fontStrip
_g_fontStrip:
    .incbin "embedded/font_strip.bin"
    .globl  _g_slotImg
_g_slotImg:
    .incbin "embedded/slot.bin"
    .globl  _g_knobImg
_g_knobImg:
    .incbin "embedded/knob.bin"
    .globl  _g_font15Strip
_g_font15Strip:
    .incbin "embedded/font15_strip.bin"
