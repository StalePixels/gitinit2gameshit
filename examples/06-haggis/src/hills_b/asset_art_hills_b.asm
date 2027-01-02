; sp.py asset: build/art/hills_ab
; symbol: art_hills_b
; Written by sp.py asset add --no-size. Remove it with: sp.py asset remove art_hills_b hills_b
; art_hills_b is the first byte of build/art/hills_ab. No length is stored after the data.

SECTION BANK_20_H

PUBLIC _art_hills_b

_art_hills_b:
    BINARY "../../build/art/hills_ab"
