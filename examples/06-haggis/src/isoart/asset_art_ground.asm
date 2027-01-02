; sp.py asset: build/art/ground.spr
; symbol: art_ground
; Written by sp.py asset add --no-size. Remove it with: sp.py asset remove art_ground isoart
; art_ground is the first byte of build/art/ground.spr. No length is stored after the data.

SECTION BANK_12_H

PUBLIC _art_ground

_art_ground:
    BINARY "../../build/art/ground.spr"
