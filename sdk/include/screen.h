/* screen.h - Pure C VT52 screen control macros for the GEMDOS 386 SDK.
 *
 * Each macro writes the Atari VT52 escape sequence to the console
 * (GEMDOS handle 1). Rows and columns for Goto_pos() are 0-based. */
#ifndef _SCREEN_H
#define _SCREEN_H

#include <osbind.h>

#define Clear_home()    Cconws("\33E")
#define Clear_eos()     Cconws("\33J")
#define Clear_down()    Cconws("\33J")
#define Clear_eol()     Cconws("\33K")
#define Clear_bol()     Cconws("\33o")
#define Clear_line()    Cconws("\33l")
#define Cur_home()      Cconws("\33H")
#define Cur_up()        Cconws("\33A")
#define Cur_down()      Cconws("\33B")
#define Cur_right()     Cconws("\33C")
#define Cur_left()      Cconws("\33D")
#define Cur_on()        Cconws("\33e")
#define Cur_off()       Cconws("\33f")
#define Save_pos()      Cconws("\33j")
#define Rest_pos()      Cconws("\33k")
#define Rev_on()        Cconws("\33p")
#define Rev_off()       Cconws("\33q")
#define Wrap_on()       Cconws("\33v")
#define Wrap_off()      Cconws("\33w")
#define Ins_line()      Cconws("\33L")
#define Del_line()      Cconws("\33M")

#define Goto_pos(r, c)  do { \
        Cconout(0x1b); Cconout('Y'); \
        Cconout((short)((r) + 32)); Cconout((short)((c) + 32)); \
    } while (0)

#define Set_fg(c)       do { Cconout(0x1b); Cconout('b'); Cconout((short)(c)); } while (0)
#define Set_bg(c)       do { Cconout(0x1b); Cconout('c'); Cconout((short)(c)); } while (0)

/* The Atari VT52 has no blinking-character attribute; these control the
 * cursor blink through XBIOS Cursconf (2 = blinking, 3 = steady). */
#define Blink_on()      Cursconf(2, 0)
#define Blink_off()     Cursconf(3, 0)

#endif /* _SCREEN_H */
