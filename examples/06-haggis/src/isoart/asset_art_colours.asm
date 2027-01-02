; sp.py asset: build/art/movers.nxp
; symbol: art_colours
; Written by sp.py asset add --no-size. Remove it with: sp.py asset remove art_colours isoart
; art_colours is the first byte of build/art/movers.nxp. No length is stored after the data.

SECTION BANK_12_H

PUBLIC _art_colours

_art_colours:
    BINARY "../../build/art/movers.nxp"
