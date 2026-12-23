/* Shared by the desktop layer's own files. A program never includes it. */
#ifndef SP_DESKTOP_MACHINE_H
#define SP_DESKTOP_MACHINE_H

#include <stdbool.h>
#include <stdint.h>

#define SP_HOST_PAGES   256
#define SP_HOST_WIDTH   640     /* one 640-mode pixel */
#define SP_HOST_HEIGHT  256
#define SP_HOST_RATE    48000   /* audio samples a second */

/* A palette entry: bits 8:0 the RRRGGGBBB colour, bit 9 Layer 2 priority. */
#define SP_HOST_PRIORITY  0x200

extern uint8_t sp_host_ram[SP_HOST_PAGES * 8192];
extern uint8_t sp_host_nr[256];
extern uint16_t sp_host_palette[8][256];
extern uint8_t sp_host_clip[4][4];          /* Layer 2, sprites, ULA, tilemap: x1 x2 y1 y2 */
extern uint8_t sp_host_attr[128][5];
extern uint8_t sp_host_patterns[16384];
extern uint8_t sp_host_border;
extern volatile uint16_t sp_host_frame;

/* machine.c: moves the display on by lines, and runs each frame that ends. */
void sp_host_tick(int lines);
void sp_host_late_frame(void);              /* a frame that the program did not come to */
void sp_host_interrupt(void);               /* runs the handler if a frame interrupt waits for it */

/* video.c: the picture as it is now, 0xFFRRGGBB. */
void sp_host_draw(uint32_t *pixels);

/* ay.c */
void sp_host_ay_select(uint8_t value);
void sp_host_ay_write(uint8_t value);
uint8_t sp_host_ay_read(void);
void sp_host_ay_render(float *stereo, int samples);

/* files.c: the appended data that sp_nex_data_open reads. */
void sp_host_data_open(const char *path);

/* window.c: SDL. */
void sp_host_window_frame(void);            /* shows the frame, plays its sound, reads the input */
void sp_host_stop(void);                    /* the program never goes on from here */
extern uint8_t sp_host_key_rows[8];         /* 1 = down; row 0 is port 0xFEFE */
extern uint8_t sp_host_key;                 /* what in_inkey returns */
extern uint8_t sp_host_joy[2];
extern uint8_t sp_host_mouse_x, sp_host_mouse_y, sp_host_mouse_buttons;

/* library.c: the handler that sp_irq_im2_on set, or a null pointer. */
extern void (*sp_irq_handler)(void);

#endif
