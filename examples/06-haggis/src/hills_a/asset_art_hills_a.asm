; sp.py asset: build/art/hills_aa
; symbol: art_hills_a
; Written by sp.py asset add --no-size. Remove it with: sp.py asset remove art_hills_a hills_a
; art_hills_a is the first byte of build/art/hills_aa. No length is stored after the data.

SECTION BANK_20_L

PUBLIC _art_hills_a

_art_hills_a:
    BINARY "../../build/art/hills_aa"
