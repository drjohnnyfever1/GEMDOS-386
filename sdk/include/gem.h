/*
 * gem.h - AES and VDI bindings for the GEMDOS 386 port.
 *
 * GEM calls use int 0x33: eax = 200 for the AES, eax = 115 for the VDI,
 * edx = pointer to the parameter block (AESPB or VDIPB).
 * All arrays and pointers are native little-endian 32-bit values.
 */
#ifndef GEM_H
#define GEM_H

#include <osbind.h>

/* ---------------- parameter blocks ---------------- */
typedef struct {
    WORD *contrl;
    WORD *global;
    WORD *intin;
    WORD *intout;
    LONG *addrin;
    LONG *addrout;
} AESPB;

typedef struct {
    WORD *contrl;
    WORD *intin;
    WORD *ptsin;
    WORD *intout;
    WORD *ptsout;
} VDIPB;

typedef struct {
    WORD g_x;
    WORD g_y;
    WORD g_w;
    WORD g_h;
} GRECT;

typedef struct {
    void *fd_addr;
    WORD  fd_w;
    WORD  fd_h;
    WORD  fd_wdwidth;
    WORD  fd_stand;
    WORD  fd_nplanes;
    WORD  fd_r1;
    WORD  fd_r2;
    WORD  fd_r3;
} MFDB;

LONG trap2_gem(ULONG selector, void *pb);

/* AES arrays of the calling program (filled by the AES). */
extern WORD aes_control[5];
extern WORD aes_global[15];
extern WORD aes_intin[16];
extern WORD aes_intout[7];
extern LONG aes_addrin[3];
extern LONG aes_addrout[1];
extern WORD *control;
extern WORD *global;
extern WORD *int_in;
extern WORD *int_out;
extern LONG *addr_in;
extern LONG *addr_out;
extern AESPB *aes_pb;

/* VDI arrays of the calling program. */
extern WORD vdi_contrl[12];
extern WORD vdi_intin[256];
extern WORD vdi_ptsin[256];
extern WORD vdi_intout[128];
extern WORD vdi_ptsout[128];
extern WORD *contrl;
extern WORD *intin;
extern WORD *ptsin;
extern WORD *intout;
extern WORD *ptsout;
extern VDIPB *vdi_pb;

/* ---------------- AES ---------------- */
#define AP_VERSION  aes_global[0]
#define AP_COUNT    aes_global[1]
#define AP_ID       aes_global[2]
#define AP_PRIVATE  (*(LONG *)&aes_global[3])
#define AP_PTREE    (*(void **)&aes_global[5])
#define AP_1RESV    (*(void **)&aes_global[7])
#define AP_2RESV    (*(void **)&aes_global[9])
#define AP_3RESV    (*(void **)&aes_global[11])
#define AP_4RESV    (*(void **)&aes_global[13])
#define gl_apid     aes_global[2]

/* evnt_multi() flags */
#define MU_KEYBD    0x0001
#define MU_BUTTON   0x0002
#define MU_M1       0x0004
#define MU_M2       0x0008
#define MU_MESAG    0x0010
#define MU_TIMER    0x0020

/* messages */
#define MN_SELECTED 10
#define WM_REDRAW   20
#define WM_TOPPED   21
#define WM_CLOSED   22
#define WM_FULLED   23
#define WM_ARROWED  24
#define WM_HSLID    25
#define WM_VSLID    26
#define WM_SIZED    27
#define WM_MOVED    28
#define WM_NEWTOP   29
#define WM_UNTOPPED 30
#define WM_ONTOP    31
#define AC_OPEN     40
#define AC_CLOSE    41

/* window components */
#define NAME        0x0001
#define CLOSER      0x0002
#define FULLER      0x0004
#define MOVER       0x0008
#define INFO        0x0010
#define SIZER       0x0020
#define UPARROW     0x0040
#define DNARROW     0x0080
#define VSLIDE      0x0100
#define LFARROW     0x0200
#define RTARROW     0x0400
#define HSLIDE      0x0800

/* wind_get()/wind_set() fields */
#define WF_KIND      1
#define WF_NAME      2
#define WF_INFO      3
#define WF_WXYWH     4
#define WF_CXYWH     5
#define WF_PXYWH     6
#define WF_FXYWH     7
#define WF_HSLIDE    8
#define WF_VSLIDE    9
#define WF_TOP      10
#define WF_FIRSTXYWH 11
#define WF_NEXTXYWH 12
#define WF_NEWDESK  14
#define WF_HSLSIZ   15
#define WF_VSLSIZ   16
#define WF_SCREEN   17

#define WC_BORDER   0
#define WC_WORK     1

#define END_UPDATE  0
#define BEG_UPDATE  1
#define END_MCTRL   2
#define BEG_MCTRL   3

/* graf_mouse() forms */
#define ARROW        0
#define TEXT_CRSR    1
#define BUSYBEE      2
#define BUSY_BEE     2
#define POINT_HAND   3
#define FLAT_HAND    4
#define THIN_CROSS   5
#define THICK_CROSS  6
#define OUTLN_CROSS  7
#define USER_DEF   255
#define M_OFF      256
#define M_ON       257

WORD appl_init(void);
WORD appl_exit(void);
WORD appl_find(const char *name);
UWORD evnt_keybd(void);
WORD evnt_button(WORD clicks, UWORD mask, UWORD state,
                 WORD *mx, WORD *my, WORD *button, WORD *kstate);
WORD evnt_mouse(WORD flags, WORD x, WORD y, WORD w, WORD h,
                WORD *mx, WORD *my, WORD *button, WORD *kstate);
WORD evnt_mesag(WORD *msg);
WORD evnt_timer(UWORD locnt, UWORD hicnt);
WORD evnt_multi(UWORD flags, UWORD bclk, UWORD bmsk, UWORD bst,
                UWORD m1flags, UWORD m1x, UWORD m1y, UWORD m1w, UWORD m1h,
                UWORD m2flags, UWORD m2x, UWORD m2y, UWORD m2w, UWORD m2h,
                WORD *msg, UWORD tlc, UWORD thc,
                WORD *mx, WORD *my, WORD *button, WORD *kstate,
                WORD *key, WORD *nclicks);
WORD evnt_dclick(WORD rate, WORD setit);
WORD form_alert(WORD defbut, const char *str);
WORD form_do(void *tree, WORD startobj);
WORD form_dial(WORD flag, WORD lx, WORD ly, WORD lw, WORD lh,
               WORD bx, WORD by, WORD bw, WORD bh);
WORD form_center(void *tree, WORD *cx, WORD *cy, WORD *cw, WORD *ch);
WORD graf_handle(WORD *wchar, WORD *hchar, WORD *wbox, WORD *hbox);
WORD graf_mouse(WORD mode, void *form);
void graf_mkstate(WORD *mx, WORD *my, WORD *buttons, WORD *kstate);
WORD wind_create(WORD kind, WORD x, WORD y, WORD w, WORD h);
WORD wind_open(WORD handle, WORD x, WORD y, WORD w, WORD h);
WORD wind_close(WORD handle);
WORD wind_delete(WORD handle);
WORD wind_get(WORD handle, WORD field, WORD *w1, WORD *w2, WORD *w3, WORD *w4);
WORD wind_set(WORD handle, WORD field, WORD w1, WORD w2, WORD w3, WORD w4);
WORD wind_set_string(WORD handle, WORD field, const char *str);
WORD wind_find(WORD x, WORD y);
WORD wind_update(WORD flag);
WORD wind_calc(WORD type, WORD kind, WORD ix, WORD iy, WORD iw, WORD ih,
               WORD *ox, WORD *oy, WORD *ow, WORD *oh);
WORD menu_bar(void *tree, WORD show);
WORD menu_register(WORD ap_id, const char *str);

/* ---------------- VDI ---------------- */
#define FIS_HOLLOW  0
#define FIS_SOLID   1
#define FIS_PATTERN 2
#define FIS_HATCH   3
#define FIS_USERDEF 4

#define MD_REPLACE  1
#define MD_TRANS    2
#define MD_XOR      3
#define MD_ERASE    4

void v_opnvwk(WORD *work_in, WORD *handle, WORD *work_out);
void v_clsvwk(WORD handle);
void v_clrwk(WORD handle);
void v_gtext(WORD handle, WORD x, WORD y, const char *str);
WORD vsf_color(WORD handle, WORD color);
WORD vsf_interior(WORD handle, WORD style);
WORD vsf_style(WORD handle, WORD style);
WORD vsl_color(WORD handle, WORD color);
WORD vst_color(WORD handle, WORD color);
WORD vswr_mode(WORD handle, WORD mode);
void vr_recfl(WORD handle, WORD *pxy);
void v_pline(WORD handle, WORD count, WORD *pxy);
void vs_clip(WORD handle, WORD clip_flag, WORD *pxy);

#endif /* GEM_H */
