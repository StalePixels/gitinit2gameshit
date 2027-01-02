; sp.py asset: build/art/hills_ad
; symbol: art_hills_d
; Written by sp.py asset add --no-size. Remove it with: sp.py asset remove art_hills_d hills_d
; art_hills_d is the first byte of build/art/hills_ad. No length is stored after the data.

SECTION BANK_21_H

PUBLIC _art_hills_d

_art_hills_d:
    BINARY "../../build/art/hills_ad"
