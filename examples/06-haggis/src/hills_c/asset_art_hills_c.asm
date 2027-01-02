; sp.py asset: build/art/hills_ac
; symbol: art_hills_c
; Written by sp.py asset add --no-size. Remove it with: sp.py asset remove art_hills_c hills_c
; art_hills_c is the first byte of build/art/hills_ac. No length is stored after the data.

SECTION BANK_21_L

PUBLIC _art_hills_c

_art_hills_c:
    BINARY "../../build/art/hills_ac"
