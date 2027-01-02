; sp.py asset: build/art/panel.nxp
; symbol: panel_colours
; Written by sp.py asset add --no-size. Remove it with: sp.py asset remove panel_colours game
; panel_colours is the first byte of build/art/panel.nxp. No length is stored after the data.

SECTION BANK_22

PUBLIC _panel_colours

_panel_colours:
    BINARY "../../build/art/panel.nxp"
