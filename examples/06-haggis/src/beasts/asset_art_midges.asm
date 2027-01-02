; sp.py asset: build/art/midges.spr
; symbol: art_midges
; Written by sp.py asset add --no-size. Remove it with: sp.py asset remove art_midges beasts
; art_midges is the first byte of build/art/midges.spr. No length is stored after the data.

SECTION BANK_15_L

PUBLIC _art_midges

_art_midges:
    BINARY "../../build/art/midges.spr"
