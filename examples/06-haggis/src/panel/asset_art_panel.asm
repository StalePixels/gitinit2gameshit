; sp.py asset: build/art/panel.nxt
; symbol: art_panel
; Written by sp.py asset add --no-size. Remove it with: sp.py asset remove art_panel panel
; art_panel is the first byte of build/art/panel.nxt. No length is stored after the data.

SECTION BANK_15_H

PUBLIC _art_panel

_art_panel:
    BINARY "../../build/art/panel.nxt"
