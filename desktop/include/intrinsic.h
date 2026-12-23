/* The desktop build's <intrinsic.h>. */
#ifndef SP_DESKTOP_INTRINSIC_H
#define SP_DESKTOP_INTRINSIC_H

void intrinsic_di(void);
void intrinsic_ei(void);
void intrinsic_halt(void);      /* until the next frame interrupt */
#define intrinsic_nop()   ((void)0)
#define intrinsic_im_1()  ((void)0)
#define intrinsic_im_2()  ((void)0)

#endif
