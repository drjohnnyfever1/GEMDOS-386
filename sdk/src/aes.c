/*
 * aes.c - AES bindings for the GEMDOS 386 port.
 *
 * Opcode, control counts and int_in/addr_in layouts follow desk/gembind.c
 * and include/aesdefs.h.  The call is int 0x33 with eax = 200 and
 * edx = pointer to the AESPB.
 */
#include <gem.h>

WORD aes_control[5];
WORD aes_global[15];
WORD aes_intin[16];
WORD aes_intout[7];
LONG aes_addrin[3];
LONG aes_addrout[1];

WORD *control = aes_control;
WORD *global  = aes_global;
WORD *int_in  = aes_intin;
WORD *int_out = aes_intout;
LONG *addr_in = aes_addrin;
LONG *addr_out = aes_addrout;

static AESPB pb = {
    aes_control, aes_global, aes_intin, aes_intout, aes_addrin, aes_addrout
};
AESPB *aes_pb = &pb;

/*
 * control[0] opcode
 * control[1] int_in count
 * control[2] int_out count
 * control[3] addr_in count
 * control[4] addr_out count
 */
static void aes_crysbind(WORD opcode, WORD nintin, WORD nintout, WORD naddrin)
{
    aes_control[0] = opcode;
    aes_control[1] = nintin;
    aes_control[2] = nintout;
    aes_control[3] = naddrin;
    aes_control[4] = 0;
    trap2_gem(200, &pb);
}

WORD appl_init(void)
{
    pb.contrl = aes_control;
    pb.global = aes_global;
    pb.intin = aes_intin;
    pb.intout = aes_intout;
    pb.addrin = aes_addrin;
    pb.addrout = aes_addrout;
    aes_crysbind(10, 0, 1, 0);
    return aes_intout[0];
}

WORD appl_exit(void)
{
    aes_crysbind(19, 0, 1, 0);
    return aes_intout[0];
}

WORD appl_find(const char *name)
{
    aes_addrin[0] = (LONG)name;
    aes_crysbind(13, 0, 1, 1);
    return aes_intout[0];
}

UWORD evnt_keybd(void)
{
    aes_crysbind(20, 0, 1, 0);
    return (UWORD)aes_intout[0];
}

WORD evnt_button(WORD clicks, UWORD mask, UWORD state,
                 WORD *mx, WORD *my, WORD *button, WORD *kstate)
{
    aes_intin[0] = clicks;
    aes_intin[1] = (WORD)mask;
    aes_intin[2] = (WORD)state;
    aes_crysbind(21, 3, 5, 0);
    *mx = aes_intout[1];
    *my = aes_intout[2];
    *button = aes_intout[3];
    *kstate = aes_intout[4];
    return aes_intout[0];
}

WORD evnt_mouse(WORD flags, WORD x, WORD y, WORD w, WORD h,
                WORD *mx, WORD *my, WORD *button, WORD *kstate)
{
    aes_intin[0] = flags;
    aes_intin[1] = x;
    aes_intin[2] = y;
    aes_intin[3] = w;
    aes_intin[4] = h;
    aes_crysbind(22, 5, 5, 0);
    *mx = aes_intout[1];
    *my = aes_intout[2];
    *button = aes_intout[3];
    *kstate = aes_intout[4];
    return aes_intout[0];
}

WORD evnt_mesag(WORD *msg)
{
    aes_addrin[0] = (LONG)msg;
    aes_crysbind(23, 0, 1, 1);
    return aes_intout[0];
}

WORD evnt_timer(UWORD locnt, UWORD hicnt)
{
    aes_intin[0] = (WORD)locnt;
    aes_intin[1] = (WORD)hicnt;
    aes_crysbind(24, 2, 1, 0);
    return aes_intout[0];
}

WORD evnt_multi(UWORD flags, UWORD bclk, UWORD bmsk, UWORD bst,
                UWORD m1flags, UWORD m1x, UWORD m1y, UWORD m1w, UWORD m1h,
                UWORD m2flags, UWORD m2x, UWORD m2y, UWORD m2w, UWORD m2h,
                WORD *msg, UWORD tlc, UWORD thc,
                WORD *mx, WORD *my, WORD *button, WORD *kstate,
                WORD *key, WORD *nclicks)
{
    aes_intin[0] = (WORD)flags;
    aes_intin[1] = (WORD)bclk;
    aes_intin[2] = (WORD)bmsk;
    aes_intin[3] = (WORD)bst;
    aes_intin[4] = (WORD)m1flags;
    aes_intin[5] = (WORD)m1x;
    aes_intin[6] = (WORD)m1y;
    aes_intin[7] = (WORD)m1w;
    aes_intin[8] = (WORD)m1h;
    aes_intin[9] = (WORD)m2flags;
    aes_intin[10] = (WORD)m2x;
    aes_intin[11] = (WORD)m2y;
    aes_intin[12] = (WORD)m2w;
    aes_intin[13] = (WORD)m2h;
    aes_intin[14] = (WORD)tlc;
    aes_intin[15] = (WORD)thc;
    aes_addrin[0] = (LONG)msg;

    /* evnt_multi is the one call with 16 int_in words. */
    aes_control[0] = 25;
    aes_control[1] = 16;
    aes_control[2] = 7;
    aes_control[3] = 1;
    aes_control[4] = 0;
    trap2_gem(200, &pb);

    *mx = aes_intout[1];
    *my = aes_intout[2];
    *button = aes_intout[3];
    *kstate = aes_intout[4];
    *key = aes_intout[5];
    *nclicks = aes_intout[6];
    return aes_intout[0];
}

WORD evnt_dclick(WORD rate, WORD setit)
{
    aes_intin[0] = rate;
    aes_intin[1] = setit;
    aes_crysbind(26, 2, 1, 0);
    return aes_intout[0];
}

WORD menu_bar(void *tree, WORD show)
{
    aes_intin[0] = show;
    aes_addrin[0] = (LONG)tree;
    aes_crysbind(30, 1, 1, 1);
    return aes_intout[0];
}

WORD form_do(void *tree, WORD startobj)
{
    aes_intin[0] = startobj;
    aes_addrin[0] = (LONG)tree;
    aes_crysbind(50, 1, 1, 1);
    return aes_intout[0];
}

WORD form_dial(WORD flag, WORD lx, WORD ly, WORD lw, WORD lh,
               WORD bx, WORD by, WORD bw, WORD bh)
{
    aes_intin[0] = flag;
    aes_intin[1] = lx;
    aes_intin[2] = ly;
    aes_intin[3] = lw;
    aes_intin[4] = lh;
    aes_intin[5] = bx;
    aes_intin[6] = by;
    aes_intin[7] = bw;
    aes_intin[8] = bh;
    aes_crysbind(51, 9, 1, 0);
    return aes_intout[0];
}

WORD form_alert(WORD defbut, const char *str)
{
    aes_intin[0] = defbut;
    aes_addrin[0] = (LONG)str;
    aes_crysbind(52, 1, 1, 1);
    return aes_intout[0];
}

WORD form_center(void *tree, WORD *cx, WORD *cy, WORD *cw, WORD *ch)
{
    aes_addrin[0] = (LONG)tree;
    aes_crysbind(54, 0, 5, 1);
    *cx = aes_intout[1];
    *cy = aes_intout[2];
    *cw = aes_intout[3];
    *ch = aes_intout[4];
    return aes_intout[0];
}

WORD graf_handle(WORD *wchar, WORD *hchar, WORD *wbox, WORD *hbox)
{
    aes_crysbind(77, 0, 5, 0);
    *wchar = aes_intout[1];
    *hchar = aes_intout[2];
    *wbox = aes_intout[3];
    *hbox = aes_intout[4];
    return aes_intout[0];
}

WORD graf_mouse(WORD mode, void *form)
{
    aes_intin[0] = mode;
    aes_addrin[0] = (LONG)form;
    aes_crysbind(78, 1, 1, 1);
    return aes_intout[0];
}

void graf_mkstate(WORD *mx, WORD *my, WORD *buttons, WORD *kstate)
{
    aes_crysbind(79, 0, 5, 0);
    *mx = aes_intout[1];
    *my = aes_intout[2];
    *buttons = aes_intout[3];
    *kstate = aes_intout[4];
}

WORD wind_create(WORD kind, WORD x, WORD y, WORD w, WORD h)
{
    aes_intin[0] = kind;
    aes_intin[1] = x;
    aes_intin[2] = y;
    aes_intin[3] = w;
    aes_intin[4] = h;
    aes_crysbind(100, 5, 1, 0);
    return aes_intout[0];
}

WORD wind_open(WORD handle, WORD x, WORD y, WORD w, WORD h)
{
    aes_intin[0] = handle;
    aes_intin[1] = x;
    aes_intin[2] = y;
    aes_intin[3] = w;
    aes_intin[4] = h;
    aes_crysbind(101, 5, 1, 0);
    return aes_intout[0];
}

WORD wind_close(WORD handle)
{
    aes_intin[0] = handle;
    aes_crysbind(102, 1, 1, 0);
    return aes_intout[0];
}

WORD wind_delete(WORD handle)
{
    aes_intin[0] = handle;
    aes_crysbind(103, 1, 1, 0);
    return aes_intout[0];
}

WORD wind_get(WORD handle, WORD field, WORD *w1, WORD *w2, WORD *w3, WORD *w4)
{
    aes_intin[0] = handle;
    aes_intin[1] = field;
    aes_crysbind(104, 2, 5, 0);
    *w1 = aes_intout[1];
    *w2 = aes_intout[2];
    *w3 = aes_intout[3];
    *w4 = aes_intout[4];
    return aes_intout[0];
}

WORD wind_set(WORD handle, WORD field, WORD w1, WORD w2, WORD w3, WORD w4)
{
    aes_intin[0] = handle;
    aes_intin[1] = field;
    aes_intin[2] = w1;
    aes_intin[3] = w2;
    aes_intin[4] = w3;
    aes_intin[5] = w4;
    aes_crysbind(105, 6, 1, 0);
    return aes_intout[0];
}

/*
 * WF_NAME and WF_INFO take a pointer, which the AES reads as a 32-bit
 * little-endian long starting at int_in[2].
 */
WORD wind_set_string(WORD handle, WORD field, const char *str)
{
    ULONG p = (ULONG)str;
    aes_intin[0] = handle;
    aes_intin[1] = field;
    aes_intin[2] = (WORD)(p & 0xffff);
    aes_intin[3] = (WORD)(p >> 16);
    aes_intin[4] = 0;
    aes_intin[5] = 0;
    aes_crysbind(105, 6, 1, 0);
    return aes_intout[0];
}

WORD wind_find(WORD x, WORD y)
{
    aes_intin[0] = x;
    aes_intin[1] = y;
    aes_crysbind(106, 2, 1, 0);
    return aes_intout[0];
}

WORD wind_update(WORD flag)
{
    aes_intin[0] = flag;
    aes_crysbind(107, 1, 1, 0);
    return aes_intout[0];
}

WORD wind_calc(WORD type, WORD kind, WORD ix, WORD iy, WORD iw, WORD ih,
               WORD *ox, WORD *oy, WORD *ow, WORD *oh)
{
    aes_intin[0] = type;
    aes_intin[1] = kind;
    aes_intin[2] = ix;
    aes_intin[3] = iy;
    aes_intin[4] = iw;
    aes_intin[5] = ih;
    aes_crysbind(108, 6, 5, 0);
    *ox = aes_intout[1];
    *oy = aes_intout[2];
    *ow = aes_intout[3];
    *oh = aes_intout[4];
    return aes_intout[0];
}

/* menu_register(): opcode 35, int_in[0] = ap_id, addr_in[0] = menu string.
 * Returns the menu id (or -1).  Used by desk accessories. */
WORD menu_register(WORD ap_id, const char *str)
{
    aes_intin[0] = ap_id;
    aes_addrin[0] = (LONG)str;
    aes_crysbind(35, 1, 1, 1);
    return aes_intout[0];
}
