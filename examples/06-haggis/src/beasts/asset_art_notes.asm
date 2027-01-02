; sp.py asset: build/art/notes.spr
; symbol: art_notes
; Written by sp.py asset add --no-size. Remove it with: sp.py asset remove art_notes beasts
; art_notes is the first byte of build/art/notes.spr. No length is stored after the data.

SECTION BANK_15_L

PUBLIC _art_notes

_art_notes:
    BINARY "../../build/art/notes.spr"
