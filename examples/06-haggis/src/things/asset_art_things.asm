; sp.py asset: build/art/things.spr
; symbol: art_things
; Written by sp.py asset add --no-size. Remove it with: sp.py asset remove art_things things
; art_things is the first byte of build/art/things.spr. No length is stored after the data.

SECTION BANK_13_H

PUBLIC _art_things

_art_things:
    BINARY "../../build/art/things.spr"
