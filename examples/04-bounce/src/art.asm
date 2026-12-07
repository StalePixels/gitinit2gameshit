; Sprite patterns made by sp.py gfx from the PNG files in art/ (see the Makefile).
; The paths are relative to the project folder, where the assembler runs.

SECTION rodata_user

PUBLIC _pattern_ball8
PUBLIC _pattern_paddle8
PUBLIC _pattern_ball4
PUBLIC _palette_ball4

_pattern_ball8:   BINARY "build/art/ball.spr"
_pattern_paddle8: BINARY "build/art/paddle.spr"
_pattern_ball4:   BINARY "build/art/ball4.spr"
_palette_ball4:   BINARY "build/art/ball4.nxp"
