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
    .globl  _g_sbDrawCaller
_g_sbDrawCaller:
    .long   0
    .globl  _g_sbUpdateCaller
_g_sbUpdateCaller:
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
.globl  _g_font24Atlas
_g_font24Atlas:
.incbin "embedded/font24-atlas.bin"
    .globl  _g_showTextBlob
_g_showTextBlob:
    .incbin "embedded/showtext.bin"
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
/* ---- ShowTextB cdecl wrapper ------------------------------------------
   void SbShowTextBAsm(void* g, int x, int y, const char* key,
                       int r, int gr, int b, int a, void* font,
                       int center, int line, void* fn)
   Pushes the 11 ShowTextB arguments (__stdcall, ret 0x2c) and calls fn.
   Keeping the argument staging in asm avoids the compiler's unusual
   handling of 11-argument __stdcall calls. */
    .globl  _SbShowTextBAsm
_SbShowTextBAsm:
    pushl   %ebp
    movl    %esp, %ebp
    pushl   0x30(%ebp)        /* arg11 line */
    pushl   0x2c(%ebp)        /* arg10 center */
    pushl   0x28(%ebp)        /* arg9 font */
    pushl   0x24(%ebp)        /* arg8 a */
    pushl   0x20(%ebp)        /* arg7 b */
    pushl   0x1c(%ebp)        /* arg6 gr */
    pushl   0x18(%ebp)        /* arg5 r */
    pushl   0x14(%ebp)        /* arg4 key (char*) */
    pushl   0x10(%ebp)        /* arg3 y */
    pushl   0xc(%ebp)         /* arg2 x */
    pushl   8(%ebp)           /* arg1 Graphics* */
    call    *0x34(%ebp)       /* ShowTextB: 11 args, ret 0x2c */
    popl    %ebp
    ret

/* ---- ShowTextA cdecl wrapper ------------------------------------------
   void SbShowTextAAsm(void* g, int x, int y, const char* text,
                       int r, int gr, int b, int a, void* font,
                       int center, int spacing, void* fn)
   ShowTextA takes 11 arguments but returns with ret 0x28 (10 args).
   Push all 11, call it, then drop the one leftover argument. */
    .globl  _SbShowTextAAsm
_SbShowTextAAsm:
    pushl   %ebp
    movl    %esp, %ebp
    pushl   0x30(%ebp)        /* arg11 spacing */
    pushl   0x2c(%ebp)        /* arg10 center */
    pushl   0x28(%ebp)        /* arg9 font */
    pushl   0x24(%ebp)        /* arg8 a */
    pushl   0x20(%ebp)        /* arg7 b */
    pushl   0x1c(%ebp)        /* arg6 gr */
    pushl   0x18(%ebp)        /* arg5 r */
    pushl   0x14(%ebp)        /* arg4 text (char*) */
    pushl   0x10(%ebp)        /* arg3 y */
    pushl   0xc(%ebp)         /* arg2 x */
    pushl   8(%ebp)           /* arg1 Graphics* */
    call    *0x34(%ebp)       /* ShowTextA */
    addl    $4, %esp          /* ret 0x28 left arg11 on the stack */
    popl    %ebp
    ret

/* ---- 5077 localization key shim ----------------------------------------
   ShowTextB's relocated copy calls SbTranslateKeyTrampoline instead of
   0x5195D0.  Entry: ECX=key, ESI=SeyString destination (same as 0x5195D0).
   C helper: void SbTranslateKeyC(const char* key, void* dest) */
    .globl  _SbTranslateKeyTrampoline
_SbTranslateKeyTrampoline:
    pushl   %esi              /* arg2 dest */
    pushl   %ecx              /* arg1 key */
    call    _SbTranslateKeyC
    addl    $8, %esp
    movl    %esi, %eax        /* 0x5195D0 returns the destination string */
    ret

/* void SbCallOrigTranslate(const char* key, void* dest)
   Calls the real 0x5195D0 with ECX=key and ESI=dest, preserving ESI. */
    .globl  _SbCallOrigTranslate
_SbCallOrigTranslate:
    pushl   %esi
    movl    8(%esp), %ecx     /* key */
    movl    12(%esp), %esi    /* dest */
    movl    $0x5195D0, %eax
    call    *%eax
    popl    %esi
    ret

/* void SbSetString(void* dest, const char* value)
   SexyString constructor 0x404450 (ECX=dest, stack value). */
    .globl  _SbSetString
_SbSetString:
    movl    4(%esp), %ecx     /* dest */
    movl    8(%esp), %eax     /* value */
    pushl   %eax
    movl    $0x404450, %edx
    call    *%edx
    ret

/* ---- Graphics::DrawImage wrappers (game Graphics in EAX) -------------- */
/* void SbDrawImageAsm(void* g, void* image, int x, int y)
   calls 0x587150 (Graphics* in EAX, Image* in EBX, stack x,y) */
    .globl  _SbDrawImageAsm
_SbDrawImageAsm:
    pushl   %ebp
    movl    %esp, %ebp
    pushl   %ebx
    pushl   0x14(%ebp)        /* y */
    pushl   0x10(%ebp)        /* x */
    movl    0xc(%ebp), %ebx   /* image */
    movl    8(%ebp), %eax     /* Graphics* */
    movl    $0x587150, %edx
    call    *%edx
    popl    %ebx
    popl    %ebp
    ret

/* void SbDrawButtonImageAsm(void* g, void* image, int x, int y)
   calls 0x512950 (Image* in EAX, Graphics* in ECX, stack x,y,0.75f,1.0f) */
    .globl  _SbDrawButtonImageAsm
_SbDrawButtonImageAsm:
    pushl   %ebp
    movl    %esp, %ebp
    pushl   %ebx
    subl    $0x10, %esp
    fildl   0x10(%ebp)           /* x (int -> float, 5077 uses fild) */
    fstps   0(%esp)
    fildl   0x14(%ebp)           /* y (int -> float) */
    fstps   4(%esp)
    movl    $0x3f400000, 8(%esp) /* 0.75f */
    movl    $0x3f800000, 0xc(%esp) /* 1.0f */
    movl    0xc(%ebp), %eax      /* image */
    movl    8(%ebp), %ecx        /* Graphics* */
    movl    $0x512950, %edx
    call    *%edx
    addl    $0x10, %esp
    popl    %ebx
    popl    %ebp
    ret

/* void SbDrawImage9Asm(void* g, void* image, int x, int y, int w, int h)
   calls 0x587900 (Image* in EAX, rect in EBX, Graphics* pushed) */
    .globl  _SbDrawImage9Asm
_SbDrawImage9Asm:
    pushl   %ebp
    movl    %esp, %ebp
    pushl   %ebx
    subl    $0x10, %esp
    movl    0x10(%ebp), %eax
    movl    %eax, 0(%esp)        /* x */
    movl    0x14(%ebp), %eax
    movl    %eax, 4(%esp)        /* y */
    movl    0x18(%ebp), %eax
    movl    %eax, 8(%esp)        /* w */
    movl    0x1c(%ebp), %eax
    movl    %eax, 0xc(%esp)      /* h */
    leal    0(%esp), %ebx        /* rect */
    movl    0xc(%ebp), %eax      /* image */
    pushl   8(%ebp)              /* Graphics* argument */
    movl    $0x587900, %edx
    call    *%edx
    addl    $0x10, %esp
    popl    %ebx
    popl    %ebp
    ret

/* ---- 5077-style Screen virtual thunks (thiscall -> cdecl C helpers) ---- */
    .text
    .globl  _SbUpdateThunk
_SbUpdateThunk:
    movl    (%esp), %eax
    movl    %eax, _g_sbUpdateCaller
    pushl   %ecx
    call    _SbUpdateC
    addl    $4, %esp
    ret

    .globl  _SbDrawThunk
_SbDrawThunk:
    movl    (%esp), %eax     /* return address into the game's draw pipeline */
    movl    %eax, _g_sbDrawCaller
    pushl   4(%esp)          /* Graphics* g */
    pushl   %ecx             /* this */
    call    _SbDrawC
    addl    $8, %esp
    ret     $4

    .globl  _SbMouseUpThunk
_SbMouseUpThunk:
    pushl   16(%esp)         /* arg4 */
    pushl   16(%esp)         /* arg3 */
    pushl   16(%esp)         /* arg2 (y) */
    pushl   16(%esp)         /* arg1 (x) */
    pushl   %ecx             /* this */
    call    _SbMouseUpC
    addl    $20, %esp
    ret     $16

    .globl  _SbMouseWheelThunk
_SbMouseWheelThunk:
    pushl   4(%esp)          /* delta */
    pushl   %ecx             /* this */
    call    _SbMouseWheelC
    addl    $8, %esp
    ret     $4

/* ---- 5077-style native NameDialog hooks (Save Name/Flags/Sun/Rename) ---- */
    .text
    .globl  _SbNamePromptHook
_SbNamePromptHook:
    cmpl    $0, _g_sbDialogMode
    je      1f
    pushl   _g_sbDialogPrompt
    jmp     *_g_sbJmp45D65D
1:  pushl   $0x66880C
    jmp     *_g_sbJmp45D65D

    .globl  _SbNameTitleHook
_SbNameTitleHook:
    cmpl    $0, _g_sbDialogMode
    je      1f
    movl    _g_sbDialogTitle, %edi
    movb    $1, 0x7C(%esp)
1:  movl    %edi, %eax
    movl    %ebp, 0x28(%esp)
    jmp     *_g_sbJmp45D68D

    .globl  _SbNameLimitHook
_SbNameLimitHook:
    cmpl    $0, _g_sbDialogMode
    je      1f
    movl    _g_sbDialogLimit, %ecx
    movl    %ecx, 0xF0(%eax)
    jmp     *_g_sbJmp45D79C
1:  movl    $0xC, 0xF0(%eax)
    jmp     *_g_sbJmp45D79C

    .globl  _SbNameFindWindowsHook
_SbNameFindWindowsHook:
    pushl   %edi
    cmpl    $0, _g_sbDialogMode
    je      1f
    pushl   $0x64
    jmp     2f
1:  pushl   $0x1D
2:  call    *%edx
    jmp     *_g_sbJmp451292

    .globl  _SbNamePassFindCorHook
_SbNamePassFindCorHook:
    cmpl    $0, _g_sbDialogMode
    je      1f
    jmp     *_g_sbJmp4512FA
1:  call    *_g_sbFn51CE10
    jmp     *_g_sbJmp4512FA

    .globl  _SbNameClearHook
_SbNameClearHook:
    movl    $0, _g_sbDialogMode
    movl    0x134(%eax), %edx
    jmp     *_g_sbJmp4512AA

    .globl  _SbNameOKHook
_SbNameOKHook:
    cmpl    $0, _g_sbDialogMode
    je      1f
    leal    0x14(%esp), %eax
    pushl   %eax
    call    _SbNameDialogOKC
    addl    $4, %esp
    testl   %eax, %eax
    je      2f
    movl    (%ebx), %eax
    movl    0x10(%esp), %esi
    pushl   $0x20
    movl    %ebx, %ecx
    jmp     *_g_sbJmp4512A4
2:  jmp     *_g_sbJmp451459
1:  cmpl    $0, 0x28(%esp)
    jmp     *_g_sbJmp45131D

/* ---- 5077 board option hooks and helpers (Init Grave / Fogable / zombies) ---- */
    .text
    .globl  _SbInitGraveHook
_SbInitGraveHook:
    movl    0x8C(%esi), %eax
    cmpl    $0x0D, 0x7F8(%eax)
    jne     1f
    cmpl    $0, _g_sbChkInitGrave
    je      2f
1:  call    *_g_sbFn41C040
    jmp     *_g_sbJmp40A7F6
2:  jmp     *_g_sbJmp40AA87

    .globl  _SbFogHook
_SbFogHook:
    movl    0x5D4(%ebp), %eax
    cmpb    $1, 0x5776(%ebp)
    jne     1f
    movl    $0x6000, %eax
    movl    %eax, 0x5D4(%ebp)
1:  jmp     *_g_sbJmp41A630

/* pushad; mov esi, ch; call 0x425840; popad */
    .globl  _SbCall425840
_SbCall425840:
    pushal
    movl    %ecx, %esi
    call    *_g_sbFn425840
    popal
    ret

/* 5077's zombie-list init: push ebx/esi/edi; edi=board; ebx=0; ecx=[board+0x8C];
   jmp 0x40ABEF.  The game routine's epilogue pops the three registers and
   returns to our caller. */
    .globl  _SbInitBoardZombies
_SbInitBoardZombies:
    pushl   %ebx
    pushl   %esi
    pushl   %edi
    movl    %ecx, %edi
    xorl    %ebx, %ebx
    movl    0x8C(%edi), %ecx
    jmp     *_g_sbJmp40ABEF