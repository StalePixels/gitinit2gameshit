; sp.py asset: build/art/buildings.spr
; symbol: art_buildings
; Written by sp.py asset add --no-size. Remove it with: sp.py asset remove art_buildings buildings
; art_buildings is the first byte of build/art/buildings.spr. No length is stored after the data.

SECTION BANK_14_L

PUBLIC _art_buildings

_art_buildings:
    BINARY "../../build/art/buildings.spr"
