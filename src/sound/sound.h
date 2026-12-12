/*
 * sound.h - a sample player: 8-bit unsigned samples from a physical
 * address to a DAC port, sent by the zxnDMA in burst mode at the rate of
 * its prescaler, so the CPU runs while a sample plays.
 *
 * The zxnDMA reads the samples with a full (physical) address (commands
 * 0xD7 and 0xDF bit 0), so the sample needs no MMU slot. A RAM page p is
 * at physical 0x40000 + p * 0x2000. The rate is 875 kHz / prescaler
 * samples a second, at every CPU speed.
 *
 * Needs core 3.03.03 or newer: the project requires that core with
 * "sp.py core set 3.03.03", which defines SP_CORE_REQUIRED (docs/tools.md).
 *
 * One sample plays at a time. While it plays the zxnDMA is busy and in
 * physical mode. sp_snd_pause and sp_snd_stop stop it and send 0xC3, which
 * puts the zxnDMA back in its normal mode for the other zxnDMA functions.
 *
 * Checks: sp_snd_play does nothing for a len of 0. Nothing else is checked.
 *
 * zsdcc, -clib=sdcc_iy.
 */

#ifndef SP_SOUND_H
#define SP_SOUND_H

#if !defined(SP_CORE_REQUIRED) || SP_CORE_REQUIRED < 0x030303
#error "the sound folder needs core 3.03.03 or newer: run sp.py core set 3.03.03 (docs/tools.md)"
#endif

#include <stdint.h>

/* The zxnDMA prescaler clock: the rate is SP_SND_CLOCK / prescaler. */
#define SP_SND_CLOCK      875000UL

/* The prescaler nearest to a rate of hz samples a second, 3425-875000. */
#define SP_SND_PRESCALER(hz) ((uint8_t)((SP_SND_CLOCK + (hz) / 2) / (hz)))

/* Physical address of byte ofs from the start of RAM page `page`. */
#define SP_SND_PAGE_ADDR(page, ofs) (0x40000UL + (uint32_t)(page) * 0x2000UL + (uint16_t)(ofs))

/* sp_snd_state values. */
#define SP_SND_IDLE      0   /* no sample, or the last one has ended */
#define SP_SND_PLAYING   1   /* started by sp_snd_play */
#define SP_SND_PAUSED    2   /* stopped by sp_snd_pause with bytes left */

/*
 * sp_snd_state
 * The player's state, in sp_snd_state.c. sp_snd_init sets the port and
 * the prescaler; the other functions keep the rest. Links in main memory.
 */
extern uint16_t sp_snd_port;        /* DAC port the samples go to */
extern uint8_t  sp_snd_prescaler;   /* zxnDMA prescaler, 1-255 */
extern uint8_t  sp_snd_state;       /* SP_SND_IDLE, SP_SND_PLAYING or SP_SND_PAUSED */
extern uint32_t sp_snd_addr;        /* physical address of the next sample */
extern uint16_t sp_snd_left;        /* samples left from sp_snd_addr */

/*
 * sp_snd_init
 * Turns the DACs on (NextReg 0x08 bit 3) and sets the DAC port and the
 * prescaler that sp_snd_play uses.
 * port: a DAC port, for example __IO_DAC_SPECDRUM (0xDF, DACs A and D).
 * prescaler: 1-255; SP_SND_PRESCALER(hz) gives it for a rate.
 * MMU: none. Calls: sp_snd_state.
 */
void sp_snd_init(uint16_t port, uint8_t prescaler);

/*
 * sp_snd_play
 * Stops the zxnDMA and plays len samples from physical address addr.
 * len: 1-65535; 0 does nothing.
 * MMU: none. Calls: sp_snd_state. Keeps: IX, IY.
 */
void sp_snd_play(uint32_t addr, uint16_t len) __preserves_regs(iyl,iyh) __z88dk_callee;

/*
 * sp_snd_stop
 * Stops the sample and sends 0xC3. The state becomes SP_SND_IDLE.
 * MMU: none. Calls: sp_snd_state. Keeps: B, DE, HL, IX, IY.
 */
void sp_snd_stop(void) __preserves_regs(b,d,e,h,l,iyl,iyh);

/*
 * sp_snd_pause
 * Stops the zxnDMA and sends 0xC3. A sample that was playing keeps its
 * place, from the zxnDMA's byte counter, for sp_snd_resume.
 * MMU: none. Calls: sp_snd_state. Keeps: IX, IY.
 */
void sp_snd_pause(void) __preserves_regs(iyl,iyh);

/*
 * sp_snd_resume
 * Plays the rest of a paused sample. Does nothing unless the state is
 * SP_SND_PAUSED.
 * MMU: none. Calls: sp_snd_play, sp_snd_state. Keeps: IX, IY.
 */
void sp_snd_resume(void) __preserves_regs(iyl,iyh);

/*
 * sp_snd_playing
 * Returns 1 while a sample is playing or paused with samples left, else 0.
 * MMU: none. Calls: sp_snd_state. Keeps: B, DE, H, IX, IY.
 */
uint8_t sp_snd_playing(void) __preserves_regs(b,d,e,h,iyl,iyh);

#endif
