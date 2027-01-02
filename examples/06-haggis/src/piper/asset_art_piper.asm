; sp.py asset: build/art/piper.spr
; symbol: art_piper
; Written by sp.py asset add --no-size. Remove it with: sp.py asset remove art_piper piper
; art_piper is the first byte of build/art/piper.spr. No length is stored after the data.

SECTION BANK_14_H

PUBLIC _art_piper

_art_piper:
    BINARY "../../build/art/piper.spr"
