// Les sons (archive zip), colles tels quels dans le programme.
    .section .rodata
    .global sxt_sounds
    .global sxt_sounds_end
    .balign 16
sxt_sounds:
    .incbin SOUNDS
sxt_sounds_end:
    .section .note.GNU-stack,"",@progbits
