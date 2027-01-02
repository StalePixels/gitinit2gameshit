; sp.py asset: build/map/glen.blk
; symbol: glen_blocks
; Written by sp.py asset add --no-size. Remove it with: sp.py asset remove glen_blocks isomap
; glen_blocks is the first byte of build/map/glen.blk. No length is stored after the data.

SECTION BANK_13_L

PUBLIC _glen_blocks

_glen_blocks:
    BINARY "../../build/map/glen.blk"
