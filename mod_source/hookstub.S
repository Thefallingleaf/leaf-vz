/* Trampoline hooks for PvZ 1.0.0.1051 (MinGW/GAS, i386). */

    .text

/* MessageWidget::DrawReanimatedText, before MatrixFromTransform.
   EAX = message, EDI = temporary transform, ESI = native matrix. */
    .globl _WaveMatrixStub
_WaveMatrixStub:
    pushl   %edi
    pushl   %eax
    call    _CenterWave
    addl    $8, %esp
    pushl   $0x4720f0
    ret

/* LawnLoadGame has a validated board in EDI. Fix game pointers first. */
    .globl _LoadedMusicStub
_LoadedMusicStub:
    movl    $0x481ce0, %eax
    call    *%eax
    pushl   %edi
    call    _FixLoadedTune
    addl    $4, %esp
    ret

/* Garden branch shares StartGameMusic's MakeSureMusicIsPlaying epilogue. */
    .globl _GardenMusicStub
_GardenMusicStub:
    pushl   (%esi)
    call    _GardenTune
    addl    $4, %esp
    movl    %eax, %edi
    pushl   $0x45b898
    ret

/* Store close normally hardcodes Zen. Re-evaluate the same garden. */
    .globl _GardenStoreMusicStub
_GardenStoreMusicStub:
    movl    %esi, %eax
    pushl   $0x522225
    pushl   $0x45b770
    ret

/* Music::StartGameMusic map fallback. ECX = Board, ESI = Music. */
    .globl _FieldMusicStub
_FieldMusicStub:
    pushl   %ecx
    pushl   %ecx
    call    _BattleFieldTune
    addl    $4, %esp
    popl    %ecx
    testl   %eax, %eax
    jz      1f
    movl    %eax, %edi
    pushl   $0x45b898
    ret
1:  movl    $3, %edi
    pushl   $0x45b870
    ret

/* Use the same GameButton/LawnButton SetLabel entry points as the
   NewOptionsDialog constructor. EDX = translated-key source string. */
    .globl _FontxSetLabel
_FontxSetLabel:
    movl    4(%esp), %ecx
    movl    8(%esp), %edx
    movl    12(%esp), %eax
    pushl   %ecx
    call    *%eax
    ret

/* SeedChooserScreen::Draw passes Graphics in EBX, tooltip on the stack.
   Forward the original call intact if the required font or layout is unavailable. */
    .globl _FontxSeedTipStub
_FontxSeedTipStub:
    pushl   4(%esp)
    pushl   %ebx
    call    _FontxSeedTip
    addl    $8, %esp
    testl   %eax, %eax
    jz      1f
    ret     $4
1:  pushl   $0x51aa50
    ret

/* ChallengeScreen::DrawButton, after translation and the locked-card check.
   For a Font6 label keep the whole string for TodDrawString. The stock
   splitter counts bytes and would lose the requested line metrics. */
    .globl _FontxCardStub
_FontxCardStub:
    pushl   $0
    pushl   %edi
    call    _ChallengeFont6
    addl    $8, %esp
    testl   %eax, %eax
    jz      1f
    movl    %eax, %ebx
    movl    0x5c(%esp), %esi
    movl    0x20(%esp), %ecx
    movl    0x24(%esp), %edx
    pushl   $0x42eb96
    ret
1:  movl    0x5c(%esp), %eax
    movl    %eax, %esi
    cmpl    $13, %eax
    jge     2f
    pushl   $0x42eb88
    ret
2:  pushl   $0x42ebd1
    ret

/* ChallengeScreen::Draw inlines the title's StringWidth and DrawString
   calls. Preserve the original Color pointer and its first component. */
    .macro FONTX_TITLE entry, resume
    .globl \entry
\entry:
    pushl   %eax
    pushl   %ecx
    pushl   %edx
    pushl   $1
    pushl   %edi
    call    _ChallengeFont6
    addl    $8, %esp
    movl    %eax, %ebx
    testl   %ebx, %ebx
    jnz     1f
    movl    0x6a7714, %ebx
1:  popl    %edx
    popl    %ecx
    popl    %eax
    pushl   $\resume
    ret
    .endm
    FONTX_TITLE _FontxSurvivalTitleStub, 0x42f1f5
    FONTX_TITLE _FontxPuzzleTitleStub, 0x42f269
    FONTX_TITLE _FontxTitleStub, 0x42f2cd

/* After DrawImage(OPTIONS_MENUBACK), before any scrollable labels. */
    .globl _OptionsBeforeLabels
_OptionsBeforeLabels:
    pushal
    call    _CaptureOptionsHeader
    popal
    xorl    %ebx, %ebx
    cmpb    %bl, 0x17c(%edi)
    pushl   $0x45cb92
    ret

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

    .p2align 2
    .globl _g_menu43Size
_g_menu43Size:
    .long .Lmenu43End - _g_menu43Track
    .globl _g_menu43Track
_g_menu43Track:
#if __has_include("embedded/menu43.mp3")
    .incbin "embedded/menu43.mp3"
#endif
.Lmenu43End:

    .p2align 2
    .globl _g_d6eSize
_g_d6eSize:
    .long .Ld6eEnd - _g_d6eTrack
    .globl _g_d6eTrack
_g_d6eTrack:
#if __has_include("embedded/d6e.mp3")
    .incbin "embedded/d6e.mp3"
#endif
.Ld6eEnd:

    .p2align 2
    .globl _g_n6eSize
_g_n6eSize:
    .long .Ln6eEnd - _g_n6eTrack
    .globl _g_n6eTrack
_g_n6eTrack:
#if __has_include("embedded/n6e.mp3")
    .incbin "embedded/n6e.mp3"
#endif
.Ln6eEnd:

    .p2align 2
    .globl _g_mg6eSize
_g_mg6eSize:
    .long .Lmg6eEnd - _g_mg6eTrack
    .globl _g_mg6eTrack
_g_mg6eTrack:
#if __has_include("embedded/mg6e.mp3")
    .incbin "embedded/mg6e.mp3"
#endif
.Lmg6eEnd:
    .p2align 2
    .globl _g_m6eSize
_g_m6eSize:
    .long .Lm6eEnd - _g_m6eTrack
    .globl _g_m6eTrack
_g_m6eTrack:
#if __has_include("embedded/m6e.mp3")
    .incbin "embedded/m6e.mp3"
#endif
.Lm6eEnd:

    .p2align 2
    .globl _g_r6eSize
_g_r6eSize:
    .long .Lr6eEnd - _g_r6eTrack
    .globl _g_r6eTrack
_g_r6eTrack:
#if __has_include("embedded/r6e.mp3")
    .incbin "embedded/r6e.mp3"
#endif
.Lr6eEnd:

    .p2align 2
    .globl _g_fleSize
_g_fleSize:
    .long .LfleEnd - _g_fleTrack
    .globl _g_fleTrack
_g_fleTrack:
#if __has_include("embedded/fle.mp3")
    .incbin "embedded/fle.mp3"
#endif
.LfleEnd:

    .p2align 2
    .globl _g_preSize
_g_preSize:
    .long .LpreEnd - _g_preTrack
    .globl _g_preTrack
_g_preTrack:
#if __has_include("embedded/pre.mp3")
    .incbin "embedded/pre.mp3"
#endif
.LpreEnd:

    .p2align 2
    .globl _g_yanKaiTTF
_g_yanKaiTTF:
    .incbin "embedded/yankai.ttf"
    .incbin "embedded/yankai-license.txt"
    .byte 0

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
    movl    %eax, _g_sbNameEditor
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
    movl    $0, _g_sbNameEditor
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

/* SeedBank::Draw. EDI is the bank and the stock numeric argument remains
   on the stack. Replace only its format string, as in the 5077 HUD. */
    .globl _EsSunFormatStub
_EsSunFormatStub:
    pushal
    pushl 4(%edi)
    call _EsSunFormat
    addl $4, %esp
    movl %eax, 28(%esp)
    popal
    pushl %eax
    pushl $0x489841
    ret

/* A survival return creates the normal underlying challenge screen before
   dispatching the modal list. The stock routine consumes one argument. */
    .globl _EsSurvivalReturnStub
_EsSurvivalReturnStub:
    pushl 4(%esp)
    movl $0x44fc30, %eax
    call *%eax
    pushal
    pushl %esi
    call _EsAfterSurvival
    addl $4, %esp
    popal
    ret $4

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

/* ======================= LeafVZ 6-x adventure hooks ======================= */

/* click on GameSelector's Adventure button: entry EAX = GameSelector* */
    .text
    .globl _Adv6xAdventureClickStub
_Adv6xAdventureClickStub:
    pushal
    pushl   %eax
    call    _Adv6xAdventureClickC
    addl    $4, %esp
    popal
    ret

/* CutScene::StartLevelIntro callsite: [esp+4] = CutScene* */
    .globl _Adv6xStartIntroStub
_Adv6xStartIntroStub:
    cmpl    $0, _g_adv6xActive
    je      1f
    pushal
    pushl   36(%esp)
    call    _Adv6xPrepareCutSceneC
    addl    $4, %esp
    popal
1:  pushl   $0x43a900
    ret

/* SeedChooserScreen ctor -> CrazyDavePickSeeds callsite: [esp+4] = chooser* */
    .globl _Adv6xDavesSeedsStub
_Adv6xDavesSeedsStub:
    cmpl    $0, _g_adv6xActive
    je      1f
    pushal
    pushl   36(%esp)
    call    _Adv6xDavesSeedsC
    addl    $4, %esp
    popal
    ret     $4
1:  pushl   $0x483f70
    ret

/* CanZombieSpawnOnLevel callsites: EAX = ZombieType, EDX = level */
    .globl _Adv6xCanSpawnStub
_Adv6xCanSpawnStub:
    cmpl    $0, _g_adv6xActive
    je      1f
    movl    _g_adv6xPoolPtr, %ecx
    movzbl  (%ecx,%eax,1), %eax
    ret
1:  pushl   $0x40d660
    ret

/* AlmanacDialog::MouseUp entry: ECX = this, [esp+4]=x [esp+8]=y [esp+12]=click */
    .globl _Adv6xAlmanacMouseUpStub
_Adv6xAlmanacMouseUpStub:
    cmpl    $0, _g_adv6xMenuOpen
    je      1f
    pushl   12(%esp)
    pushl   12(%esp)
    pushl   12(%esp)
    pushl   %ecx
    call    _Adv6xAlmanacMouseUpC
    addl    $16, %esp
    ret     $12
1:  movl    0x178(%ecx), %eax
    pushl   $0x403c66
    ret

/* ShowGameSelector callsites: ECX = LawnApp*; restore normal profile/mode first */
    .globl _Adv6xShowGameSelectorStub
_Adv6xShowGameSelectorStub:
    cmpl    $0x44feee, (%esp)
    jne     2f
    pushal
    pushl   %ecx
    call    _EsBackToList
    addl    $4, %esp
    testl   %eax, %eax
    popal
    jz      2f
    pushl   %esi
    movl    %ecx, %esi
    pushl   $0
    call    _EsSurvivalReturnStub
    popl    %esi
    ret
2:
    cmpl    $0, _g_adv6xActive
    je      1f
    pushal
    call    _Adv6xOnShowGameSelectorC
    popal
1:  pushl   $0x44f8e0
    ret

/* void Adv6xCallClickedAdventure(GameSelector*) (the game uses EAX=this) */
    .globl _Adv6xCallClickedAdventure
_Adv6xCallClickedAdventure:
    movl    4(%esp), %eax
    movl    $0x44c590, %edx
    call    *%edx
    ret

/* void Adv6xCallButtonDepress(GameSelector_ButtonListener*, int id) */
    .globl _Adv6xCallButtonDepress
_Adv6xCallButtonDepress:
    movl    4(%esp), %ecx
    pushl   8(%esp)
    movl    $0x44c8c0, %eax
    call    *%eax
    ret

/* int Adv6xEarnedGoldTrophy(LawnApp*) */
    .globl _Adv6xEarnedGoldTrophy
_Adv6xEarnedGoldTrophy:
    movl    4(%esp), %eax
    movl    $0x455c50, %edx
    call    *%edx
    movzbl  %al, %eax
    ret

/* bool Adv6xKillAlmanacDialog(LawnApp*) */
    .globl _Adv6xKillAlmanacDialog
_Adv6xKillAlmanacDialog:
    movl    4(%esp), %eax
    movl    $0x4516c0, %edx
    call    *%edx
    ret

/* void Adv6xCallNativeDavesSeeds(SeedChooserScreen*) */
    .globl _Adv6xCallNativeDavesSeeds
_Adv6xCallNativeDavesSeeds:
    movl    4(%esp), %eax
    pushl   %eax
    movl    $0x483f70, %edx
    call    *%edx
    ret

/* patch target for PlayerInfo::SaveDetails while 6-x is active (void, ret 4) */
    .globl _Adv6xSaveDetailsSkip
_Adv6xSaveDetailsSkip:
    ret     $4

/* After our own save prompt, let the game create its native ContinueDialog and
   immediately close it.  Closing the modal dialog is what restores board focus and
   calls Board::Pause(false); simply skipping it leaves the loaded save paused. */
    .globl _Adv6xSuppressContinueStub
_Adv6xSuppressContinueStub:
    cmpl    $0, _g_adv6xActive
    je      1f
    pushal
    call    _Adv6xAutoContinueC
    popal
    ret
1:  pushl   $0x450220
    ret

    .globl _Adv6xCallDoContinueDialog
_Adv6xCallDoContinueDialog:
    movl    4(%esp), %ecx
    movl    $0x450220, %eax
    call    *%eax
    ret

    .globl _Adv6xCallKillDialog
_Adv6xCallKillDialog:
    movl    4(%esp), %ecx
    pushl   8(%esp)
    movl    $0x451800, %eax
    call    *%eax
    ret

/* int Adv6xCallLawnMessageBox(app, id, hdr, lines, b1, b2, mode) */
    .globl _Adv6xCallLawnMessageBox
_Adv6xCallLawnMessageBox:
    pushl   %ebp
    movl    %esp, %ebp
    pushl   32(%ebp)
    pushl   28(%ebp)
    pushl   24(%ebp)
    pushl   20(%ebp)
    pushl   16(%ebp)
    pushl   12(%ebp)
    pushl   8(%ebp)
    movl    $0x4504b0, %eax
    call    *%eax
    popl    %ebp
    ret

/* Dancer-branch replacement for Board::RowCanHaveZombieType's StageHasPool call.
   For AQE (existing field and 6-x) return false so the original adjacent-row
   legality check runs (Dancer lanes 2/5); otherwise tail-call the game's
   StageHasPool with the caller's registers/stack intact. */
    .globl _Adv6xAqeSpawnPoolSwitch
_Adv6xAqeSpawnPoolSwitch:
    pushal
    call    _Adv6xAqeSpawnNoPool
    testl   %eax, %eax
    jne     1f
    popal
    pushl   $0x41c0d0
    ret
1:  popal
    xorl    %eax, %eax
    ret

/* ======================= DEBUG SETTINGS overlay ======================= */
/* Board::DrawGameObjects (0x416EDE): insert one synthetic RenderItem
   {type=60, zpos=0x710000, ptr=0} when any debug information display is
   enabled.  Original bytes at 0x416EDE: cmp [eax+0x768], ebx
   (39 98 68 07 00 00).  The game's editable render list lives on the
   function's stack as 12-byte entries; EDI is its element count. */
    .text
    .globl  _DbgRenderInsertStub
_DbgRenderInsertStub:
    cmpl    $0, _g_debugInfoFlags
    jne     2f
    cmpl    $0, _g_achNotice
    je      1f
2:
    leal    (%edi,%edi,2), %eax
    movl    $60, 0x18(%esp,%eax,4)
    movl    $710000, 0x1c(%esp,%eax,4)   /* decimal 710000, as in the CE table */
    movl    $0, 0x20(%esp,%eax,4)
    incl    %edi
1:
    movl    $0x6a9ec0, %eax
    movl    (%eax), %eax
    cmpl    %ebx, 0x768(%eax)
    /* absolute EXE target: rel32 would break when bass.dll is relocated */
    pushl   $0x416ee4
    ret

/* Board::DrawGameObjects switch at 0x416FA0.  Original bytes:
       mov eax,[ebx-8]   (8B 43 F8)
       cmp eax,0x18      (83 F8 18)
   Type 60 enters our overlay drawing; real types take the original path. */
    .globl  _DbgRenderSwitchStub
_DbgRenderSwitchStub:
    movl    -8(%ebx), %eax
    cmpl    $60, %eax
    je      2f
    cmpl    $0x18, %eax
    pushl   $0x416fa6
    ret
2:
    pushal
    pushl   8(%ebp)             /* Board* */
    pushl   12(%ebp)            /* Graphics* */
    call    _DebugDrawOverlayC
    addl    $8, %esp
    popal
    pushl   $0x41732e
    ret

/* void DbgGfxFill(void* g, int x, int y, int w, int h)
   Game Graphics::FillRect (0x586d50): this pointer in EAX, four stack
   arguments, callee cleans them (ret 0x10). */
    .globl  _DbgGfxFill
_DbgGfxFill:
    pushl   %ebp
    movl    %esp, %ebp
    pushl   %ebx
    pushl   24(%ebp)            /* h */
    pushl   20(%ebp)            /* w */
    pushl   16(%ebp)            /* y */
    pushl   12(%ebp)            /* x */
    movl    8(%ebp), %eax       /* Graphics* */
    movl    $0x586d50, %edx
    call    *%edx
    popl    %ebx
    popl    %ebp
    ret

/* void DbgDrawImageScaled(void* g, void* img, float x, float y, float sx, float sy)
   TodDrawImageScaledF (0x512950): Graphics* in ECX, Image* in EAX, four float
   args on the stack (cdecl, caller cleans up).  Used to draw the credits-style
   stone button at 80% size inside the scrollable options list. */
    .globl  _DbgDrawImageScaled
_DbgDrawImageScaled:
    pushl   %ebp
    movl    %esp, %ebp
    pushl   28(%ebp)            /* sy */
    pushl   24(%ebp)            /* sx */
    pushl   20(%ebp)            /* y */
    pushl   16(%ebp)            /* x */
    movl    8(%ebp), %ecx       /* Graphics* */
    movl    12(%ebp), %eax      /* Image* */
    movl    $0x512950, %edx
    call    *%edx
    addl    $16, %esp
    popl    %ebp
    ret

/* 1051 Graphics::DrawImageF image, x, y, source rectangle */
.globl _AchRegion
_AchRegion:
    movl 4(%esp),%eax
    pushl 20(%esp)
    pushl 20(%esp)
    pushl 20(%esp)
    pushl 20(%esp)
    movl $0x5876b0,%edx
    call *%edx
    ret

/* GOTY trophy draw offsets (12,345) instead of 1051 (10,390). */
.globl _AchTrophy
_AchTrophy:
    cmpl $0,_g_achMounted
    je 1f
    /* The stock call has Graphics*, x, y, cel on the stack and Image*
       in ECX. Draw the grey base before the native gold/silver cel. */
    pushal
    pushl 44(%esp)
    pushl 44(%esp)
    pushl 44(%esp)
    call _AchPedestalUnderlay
    addl $12,%esp
    popal
    flds 8(%esp)
    pushl $2
    fiaddl (%esp)
    addl $4,%esp
    fstps 8(%esp)
    flds 12(%esp)
    pushl $45
    fisubl (%esp)
    addl $4,%esp
    fstps 12(%esp)
1:  pushl $0x512570
    ret

/* 1073 trophy tooltip spans y=[250,475), 1051 uses [325,550).
   Translate only this comparison, never the actual widget mouse. */
    .globl _AchTrophyMouseY
_AchTrophyMouseY:
    movl 0xe4(%eax),%ecx
    cmpl $0,_g_achMounted
    je 1f
    addl $75,%ecx
1:  pushl $0x44b145
    ret

/* LeftFogColumn are called from two fog paths.  For 6-x FE return 5 (the
   Survival Fog Endless value) instead of the original Adventure level switch's
   fallthrough value; otherwise preserve all caller registers and tail-call. */
    .globl _Adv6xFogLeftColumnSwitch
_Adv6xFogLeftColumnSwitch:
    pushal
    call    _Adv6xFogLeftColumnForced
    testl   %eax, %eax
    jne     1f
    popal
    pushl   $0x41c1c0
    ret
1:  popal
    movl    $5, %eax
    ret

/* CheckForGameEnd's PreNewGame call.  Preserve the game's stack arguments and
   live registers, rotate the 6-x field, then run the original transition. */
    .globl _Adv6xPreNewGameSwitch
_Adv6xPreNewGameSwitch:
    pushal
    call    _Adv6xRotateLevelMap
    popal
    pushl   $0x44f560
    ret

/* 1051 achievement events. Keep the game's original arguments, registers
   and flags intact around C++ observers. */
    .macro ach_observe name, reg, target
    .globl _\name
_\name:
    pushfl
    pushal
    pushl   \reg
    call    _\name\()C
    addl    $4, %esp
    popal
    popfl
    pushl   $\target
    ret
    .endm
    ach_observe AchBegin, %eax, 0x40a550
    ach_observe AchFrame, %esi, 0x413a70
    /* CheckForGameEnd normally runs once per logic tick. Wait only while
       an achievement-only page owns the completed board. */
    .globl _AchVictory
_AchVictory:
    pushal
    pushl   %eax
    call    _AchVictoryC
    addl    $4, %esp
    testl   %eax, %eax
    popal
    jnz     1f
    pushl   $0x4524f0
1:  ret

    /* Stock file calls return a success flag in AL. EDI holds Board*.
       Save takes an extra caller-clean string, load takes it in EAX. */
    .globl _AchSave, _AchLoad
_AchSave:
    pushl   4(%esp)
    movl    $0x4820d0, %edx
    call    *%edx
    addl    $4, %esp
    testb   %al, %al
    je      2f
    pushal
    pushl   $0
    jmp     1f
_AchLoad:
    movl    $0x408de0, %edx
    call    *%edx
    testb   %al, %al
    je      2f
    pushal
    pushl   $1
1:  pushl   %edi
    call    _AchCheckpointC
    addl    $8, %esp
    popal
2:  ret

    .globl _AchPlant
_AchPlant:
    /* On successful AddPlant return, type and imitater are at +32/+36. */
    pushfl
    pushal
    pushl   72(%esp)
    pushl   72(%esp)
    pushl   %ebp
    call    _AchPlantC
    addl    $12, %esp
    popal
    popfl
    popl    %edi
    popl    %esi
    popl    %ebp
    popl    %ebx
    popl    %ecx
    ret     $16

    .globl _AchPick, _AchExpire
_AchPick:
    pushfl
    pushal
    pushl   $0
    jmp     1f
_AchExpire:
    pushfl
    pushal
    pushl   $1
1:  pushl   %esi
    call    _AchCoinC
    addl    $8, %esp
    popal
    popfl
    pushl   $0x432dd0
    ret

    .globl _AchSun, _AchPickupSun
_AchSun:
    pushl   $0x41b966
    jmp     1f
_AchPickupSun:
    pushl   $0x430a17
1:  addl    %ecx, 0x5560(%eax)
    pushfl
    pushal
    pushl   %ecx
    pushl   %eax
    call    _AchSunC
    addl    $8, %esp
    popal
    popfl
    ret

    .globl _AchBowl
_AchBowl:
    addl    $1, 0x58(%edi)
    movl    0x58(%edi), %eax
    pushfl
    pushal
    pushl   %edi
    call    _AchBowlC
    addl    $4, %esp
    popal
    popfl
    pushl   $0x462ff6
    ret

    /* Only these two paths actually damaged the target. The iteration
       tail is also reached for misses and cannot be used for kill counts. */
    .globl _AchBurn, _AchDamage
_AchBurn:
    movl    $0x532b70, %edx
    call    *%edx
    call    1f
    ret
_AchDamage:
    pushl   4(%esp)
    movl    $0x5317c0, %edx
    call    *%edx
    call    1f
    ret     $4
1:  pushfl
    pushal
    pushl   %esi
    call    _AchHitC
    addl    $4, %esp
    popal
    popfl
    ret

/* Board::SurvivalSaveScore's call to GetSurvivalFlagsCompleted (0x413260).
   Manager free saves reuse seq13; while one is active, return zero so
   SurvivalSaveScore cannot overwrite the direct PE challenge record.  Normal
   direct play preserves every register and tail-calls the original function. */
    .globl _EsSurvivalFlagsSwitch
_EsSurvivalFlagsSwitch:
    pushal
    call    _EsFreeSaveRecordGuardActive
    testl   %eax, %eax
    jne     1f
    popal
    pushl   $0x413260
    ret
1:  popal
    xorl    %eax, %eax
    ret

/* DrawZombies has already translated discovered entries. The wrapper takes
   EDX=text, EBX=rect, ESI=color, with Graphics* first on the caller's stack.
   Leave that frame intact for the stock English and fallback paths. */
    .globl _AlmanacZombieInfoSwitch
_AlmanacZombieInfoSwitch:
    pushal
    movl    36(%esp), %eax
    pushl   %ebx
    pushl   %edx
    pushl   %eax
    call    _DrawZombieInfo
    addl    $12, %esp
    testl   %eax, %eax
    popal
    jne     1f
    pushl   $0x51a040
1:  ret
