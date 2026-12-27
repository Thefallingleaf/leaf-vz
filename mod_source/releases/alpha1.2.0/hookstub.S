/* Trampoline hooks for PvZ 1.0.0.1051 (MinGW/GAS, i386). */

    .text

/* ---- NewOptionsDialog::Draw wrapper -------------------------------- */
/* calls OnDialogDraw (state), the game's own Draw, then OnDialogDrawPost
   (our rows are painted into the game's canvas inside its own draw pass) */
    .data
    .align  4
    .globl  _g_drawThis
_g_drawThis:
    .long   0
    .globl  _g_drawG
_g_drawG:
    .long   0
    .globl  _g_drawRet
_g_drawRet:
    .long   0

    .text
    .globl  _DrawHook
_DrawHook:
    pushl   %ebp
    movl    %esp, %ebp
    pushal
    movl    %ecx, _g_drawThis
    movl    4(%ebp), %eax
    movl    %eax, _g_drawRet
    movl    8(%ebp), %eax
    movl    %eax, _g_drawG
    pushl   %eax                  /* Graphics* g */
    pushl   %ecx                  /* this */
    call    _OnDialogDraw
    addl    $8, %esp
    movl    _g_drawG, %eax
    pushl   %eax                  /* arg g for the original __thiscall */
    movl    _g_drawThis, %ecx
    call    *_g_trampoline        /* original Draw (ret $4) */
    pushl   _g_drawG
    pushl   _g_drawThis
    call    _OnDialogDrawPost
    addl    $8, %esp
    popal
    movl    %esp, %ebp
    popl    %ebp
    ret     $4

/* ---- NewOptionsDialog::Resize post-hook ------------------------------ */
    .globl  _ResizeHook
_ResizeHook:
    pushl   %ebp
    movl    %esp, %ebp
    pushal
    movl    %ecx, %esi
    pushl   20(%ebp)              /* h */
    pushl   16(%ebp)              /* w */
    pushl   12(%ebp)              /* y */
    pushl   8(%ebp)               /* x */
    movl    %esi, %ecx
    call    *_g_trampoline2       /* original Resize (ret $0x10 drops args) */
    pushl   %esi
    call    _OnDialogResize
    addl    $4, %esp
    popal
    movl    %ebp, %esp
    popl    %ebp
    ret     $0x10

/* ---- C helper: call Widget::Resize via vtable +0xa0 ------------------ */
    .globl  _CallWidgetResize
_CallWidgetResize:
    pushl   %ebp
    movl    %esp, %ebp
    pushl   %esi
    movl    8(%ebp), %esi         /* widget */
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
    .globl  _g_font18Atlas
_g_font18Atlas:
    .incbin "embedded/font18-atlas.bin"
    .globl  _g_font15Atlas
_g_font15Atlas:
    .incbin "embedded/font15-atlas.bin"
    .globl  _g_slotImg
_g_slotImg:
    .incbin "embedded/slot.bin"
    .globl  _g_knobImg
_g_knobImg:
    .incbin "embedded/knob.bin"
/* ---- WidgetContainer::DrawAll (0x538240) post-hook ------------------ */
/* called for every widget: after the original (which draws the widget and
   its children) OnDrawAllPost draws our rows for the options dialog */
    .data
    .align  4
    .globl  _g_daThis
_g_daThis:
    .long   0
    .globl  _g_daG
_g_daG:
    .long   0
    .globl  _g_daRet
_g_daRet:
    .long   0
    .globl  _g_daCallerEbp
_g_daCallerEbp:
    .long   0

    .text
    .globl  _DrawAllHook
_DrawAllHook:
    pushl   %ebp
    movl    %esp, %ebp
    pushal
    movl    4(%ebp), %eax
    movl    %eax, _g_daRet
    movl    8(%esp), %eax        /* caller (widget manager draw fn) ebp */
    movl    %eax, _g_daCallerEbp
    /* save this & g in stack locals: DrawAll recurses into the children, a
       single global slot would be clobbered by the nested calls */
    movl    0xc(%ebp), %eax        /* Graphics* g */
    pushl   %eax                   /* local G   [esp+4] */
    pushl   %ecx                   /* local THIS [esp] */
    /* call the original DrawAll(flags, g) -- it restores its own prologue */
    movl    0xc(%ebp), %eax
    pushl   %eax                   /* arg2 g */
    movl    8(%ebp), %eax
    pushl   %eax                   /* arg1 flags */
    movl    8(%esp), %ecx          /* this = local THIS (esp: THIS,G -> +8 = THIS) */
    call    *_g_daTrampoline
    /* OnDrawAllPost(THIS, G) */
    movl    4(%esp), %eax          /* G */
    pushl   %eax
    movl    4(%esp), %eax          /* THIS */
    pushl   %eax
    call    _OnDrawAllPost
    addl    $8, %esp
    addl    $8, %esp               /* drop locals */
    popal
    movl    %esp, %ebp
    popl    %ebp
    ret     $8