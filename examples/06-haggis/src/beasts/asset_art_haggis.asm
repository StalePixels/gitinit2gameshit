; sp.py asset: build/art/haggis.spr
; symbol: art_haggis
; Written by sp.py asset add --no-size. Remove it with: sp.py asset remove art_haggis beasts
; art_haggis is the first byte of build/art/haggis.spr. No length is stored after the data.

SECTION BANK_15_L

PUBLIC _art_haggis

_art_haggis:
    BINARY "../../build/art/haggis.spr"
