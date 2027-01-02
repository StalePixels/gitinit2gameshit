; sp.py asset: build/art/nessie.spr
; symbol: art_nessie
; Written by sp.py asset add --no-size. Remove it with: sp.py asset remove art_nessie beasts
; art_nessie is the first byte of build/art/nessie.spr. No length is stored after the data.

SECTION BANK_15_L

PUBLIC _art_nessie

_art_nessie:
    BINARY "../../build/art/nessie.spr"
