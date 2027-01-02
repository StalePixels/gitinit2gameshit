#include <stdint.h>
#include <stddef.h>
#include "sprite/sprite.h"

/* Offsets in sp_spr_cache_t, for the assembly. The array has a size of -1,
 * which stops the compiler, when one does not match the struct. Where a
 * pointer is not 2 bytes, the C form compiles and uses no offset. */
#define C_PLACE   4
#define C_USED    6
#define C_TILE_AT 134
#define C_HAND    390
#define C_COUNT   392
typedef char sp_spr_cache_offsets_t[sizeof(uint8_t *) != 2 || (offsetof(sp_spr_cache_t, now) == 1 && offsetof(sp_spr_cache_t, tiles) == 2
    && offsetof(sp_spr_cache_t, place) == C_PLACE && offsetof(sp_spr_cache_t, used) == C_USED
    && offsetof(sp_spr_cache_t, tile_at) == C_TILE_AT && offsetof(sp_spr_cache_t, hand) == C_HAND
    && offsetof(sp_spr_cache_t, first) == C_HAND + 1 && offsetof(sp_spr_cache_t, count) == C_COUNT) ? 1 : -1];

/* The search goes once round the patterns of the cache, from the one after
 * the last that it gave away: from hand to the end, then from first to hand. */
uint8_t sp_spr_cache_get(sp_spr_cache_t *c, uint16_t tile) __naked __preserves_regs(iyl,iyh) __z88dk_callee
{
    (void)c;
    (void)tile;
__asm
    pop hl
    pop de                      ; de = c
    ex (sp),hl                  ; hl = tile; the return address goes back
    ex de,hl                    ; hl = c, de = tile
    push hl
    xor a,a
    ld (hl),a                   ; c->fresh
    inc hl
    ld b,(hl)                   ; b = c->now
    inc hl
    ld a,e
    sub a,(hl)
    inc hl
    ld a,d
    sbc a,(hl)
    jr nc,sp_spr_cache_get_no_tile ; tile is not below c->tiles
    inc hl
    ld a,(hl)
    inc hl
    ld h,(hl)
    ld l,a                      ; hl = c->place
    add hl,de
    ld a,(hl)
    pop hl                      ; hl = c
    cp a,#SP_SPR_NONE
    jr z,sp_spr_cache_get_new
    ld e,a
    add a,#C_USED               ; at most 133
    add hl,a
    ld (hl),b                   ; c->used[pattern] = c->now
    ld l,e
    ret

sp_spr_cache_get_new:
    push hl                     ; c
    push de                     ; tile
    ld d,b                      ; d = this picture
    ld e,b
    dec e                       ; e = the one before
    add hl,#C_HAND
    ld c,(hl)                   ; c = hand
    inc hl
    ld a,(hl)                   ; first
    inc hl
    add a,(hl)                  ; the end: first + count
    sub a,c
    jr z,sp_spr_cache_get_none  ; the cache has no patterns
    ld b,a                      ; patterns from hand to the end
    push hl
    add hl,#C_USED - C_COUNT
    ld a,c
    add hl,a                    ; hl = &c->used[hand]
    call sp_spr_cache_get_search
    pop bc                      ; bc = &c->count
    jr nz,sp_spr_cache_get_found
    ld h,b
    ld l,c
    dec hl
    ld c,(hl)                   ; c = first
    dec hl
    ld a,(hl)                   ; hand
    sub a,c
    jr z,sp_spr_cache_get_none
    ld b,a                      ; patterns from first to hand
    add hl,#C_USED - C_HAND
    ld a,c
    add hl,a                    ; hl = &c->used[first]
    call sp_spr_cache_get_search
    jr nz,sp_spr_cache_get_found
sp_spr_cache_get_none:
    pop de
sp_spr_cache_get_no_tile:
    pop de
    ld l,#SP_SPR_NONE
    ret

    ; hl = the first of b patterns in c->used. NZ: hl is at one that neither
    ; picture uses. Z: there is none.
sp_spr_cache_get_search:
    ld a,(hl)
    cp a,d
    jr z,sp_spr_cache_get_busy
    cp a,e
    ret nz
sp_spr_cache_get_busy:
    inc hl
    djnz sp_spr_cache_get_search ; keeps Z from the compare
    ret

sp_spr_cache_get_found:
    ld (hl),d                   ; c->used[pattern] = c->now
    pop de                      ; de = tile
    pop bc                      ; bc = c
    ld a,l
    sub a,c
    sub a,#C_USED               ; a = pattern
    ld l,a
    ld h,#0
    add hl,hl
    add hl,bc
    add hl,#C_TILE_AT           ; hl = &c->tile_at[pattern]
    ex af,af                    ; the pattern
    ld a,#1
    ld (bc),a                   ; c->fresh
    push bc
    ld c,(hl)
    ld (hl),e
    inc hl
    ld b,(hl)                   ; bc = the tile that was there
    ld (hl),d                   ; c->tile_at[pattern] = tile
    pop hl
    push hl                     ; c
    add hl,#C_PLACE
    ld a,(hl)
    inc hl
    ld h,(hl)
    ld l,a
    ex de,hl                    ; de = c->place, hl = tile
    add hl,de
    ex af,af
    ld (hl),a                   ; c->place[tile] = pattern
    ex af,af
    ld h,b
    ld l,c
    inc bc
    ld a,b
    or a,c
    jr z,sp_spr_cache_get_was_free ; 0xFFFF: no tile was there
    add hl,de
    ld (hl),#SP_SPR_NONE
sp_spr_cache_get_was_free:
    ex af,af
    pop hl
    ld c,a                      ; c = pattern
    ld e,a
    inc e                       ; e = the next hand
    add hl,#C_COUNT
    ld a,(hl)
    dec hl
    ld b,(hl)                   ; b = first
    add a,b
    cp a,e
    jr nz,sp_spr_cache_get_hand
    ld e,b
sp_spr_cache_get_hand:
    dec hl
    ld (hl),e                   ; c->hand
    ld l,c
    ret
__endasm;
}

/* The same routine in C, with the same arguments and result, for reading and
 * for copying into a program. It is not compiled.

uint8_t sp_spr_cache_get(sp_spr_cache_t *c, uint16_t tile) __z88dk_callee
{
    uint8_t *place;
    uint8_t p, n, u, end;

    c->fresh = 0;
    if (tile >= c->tiles)
        return SP_SPR_NONE;
    place = c->place + tile;
    p = *place;
    if (p == SP_SPR_NONE) {
        p = c->hand;
        end = c->first + c->count;
        for (n = c->count; n; --n) {
            u = c->used[p];
            if (u != c->now && u != (uint8_t)(c->now - 1))
                break;
            if (++p == end)
                p = c->first;
        }
        if (!n)
            return SP_SPR_NONE;             // this picture and the one before use all
        if (c->tile_at[p] != 0xFFFF)
            c->place[c->tile_at[p]] = SP_SPR_NONE;
        c->tile_at[p] = tile;
        *place = p;
        c->fresh = 1;
        c->hand = (uint8_t)(p + 1) == end ? c->first : p + 1;
    }
    c->used[p] = c->now;
    return p;
}
 */
