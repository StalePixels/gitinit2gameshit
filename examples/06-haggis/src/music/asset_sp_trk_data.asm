; sp.py asset: build/music/pipes.bin
; symbol: sp_trk_data
; Written by sp.py asset add --no-size. Remove it with: sp.py asset remove sp_trk_data music
; sp_trk_data is the first byte of build/music/pipes.bin. No length is stored after the data.

SECTION BANK_23

PUBLIC _sp_trk_data

_sp_trk_data:
    BINARY "../../build/music/pipes.bin"
