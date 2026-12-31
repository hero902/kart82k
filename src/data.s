    .section .rodata
    .align 2
    .global art_data, sound_data
art_data:
    .incbin "art.bin"
    .align 2
sound_data:
    .incbin "sound.bin"
