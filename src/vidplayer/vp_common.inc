;;
;; COMMON VARIABLES SHARED WITH VIDEO PLAYER
;;
;; The players read and write these by address (playvidp.dfc).
;; interrupts-common.asm and vp_nex.inc include this file.
;;

;;;;;;;;;
; video.h
;;;;;;;;;

PUBLIC _vbi_counter

_vbi_counter            :   defb 0    ; count 50 / 60 Hz frames

PUBLIC _video_player_vars
PUBLIC _w_layer2_page_count
PUBLIC _w_layer2_page
PUBLIC _w_layer2_palette
PUBLIC _w_audio_buffer

defc _video_player_vars = ASMPC

_w_layer2_page_count    :   defb 0    ; number of pages in L2 screen (local)  \  must be
_w_layer2_page          :   defb 0    ; destination L2 page                   |  sequential
_w_layer2_palette       :   defb 0    ; destination palette                   /  in memory
_w_audio_buffer         :   defw 0    ; destination audio buffer address (local)

PUBLIC _v_fragment_remaining
PUBLIC _v_file_fragment
PUBLIC _v_frame_count
PUBLIC _v_sector_start

_v_fragment_remaining   :   defw 0,0  ; sectors remaining in current file fragment (32-bit)
_v_file_fragment        :   defw 0    ; pointer to next file fragment (16-bit)
_v_frame_count          :   defw 0,0  ; number of video frames to play (32-bit)
_v_sector_start         :   defw 0,0  ; starting position of playback

; video player data stored in video player code
; *** must be consistent with video_stream player code

PUBLIC _video_player_info
PUBLIC _video_player_jump_table

defc _video_player_info = 0x9300
defc _video_player_jump_table = 0x9310
