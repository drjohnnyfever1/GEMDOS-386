/*
 * GEMDEMO.PRG - ring 3 GEM program built with the GEMDOS 386 SDK.
 *
 * appl_init(), open a virtual workstation, open an AES window and draw
 * into it, show a form_alert(), then close everything and return to
 * EmuDesk.  Results are written to GEMDEMO.TXT.
 */
#include <gemdos386.h>

static char logbuf[2048];
static int loglen;

static void put(const char *s)
{
    while (*s)
        logbuf[loglen++] = *s++;
}

static void putn(long v)
{
    char b[12];
    int n = 0;
    unsigned long u;
    if (v < 0) {
        logbuf[loglen++] = '-';
        u = (unsigned long)(-v);
    } else {
        u = (unsigned long)v;
    }
    do {
        b[n++] = (char)('0' + u % 10);
        u /= 10;
    } while (u);
    while (n)
        logbuf[loglen++] = b[--n];
}

static void puthex(unsigned long v)
{
    static const char h[] = "0123456789ABCDEF";
    int i;
    for (i = 28; i >= 0; i -= 4)
        logbuf[loglen++] = h[(v >> i) & 15];
}

static void nl(void)
{
    logbuf[loglen++] = '\r';
    logbuf[loglen++] = '\n';
}

static void line(const char *name, long v)
{
    put(name);
    put(" = ");
    putn(v);
    nl();
}

static void save_log(void)
{
    short h = Fcreate("GEMDEMO.TXT", 0);
    if (h >= 0) {
        Fwrite(h, loglen, logbuf);
        (void)Fclose(h);
    }
}

static void draw_window(WORD vh, WORD wh)
{
    WORD wx, wy, ww, wht;
    WORD pxy[4];
    WORD box[10];

    wind_get(wh, WF_CXYWH, &wx, &wy, &ww, &wht);
    put("work area = ");
    putn(wx); put(","); putn(wy); put(" ");
    putn(ww); put("x"); putn(wht);
    nl();

    graf_mouse(M_OFF, 0);
    pxy[0] = wx;
    pxy[1] = wy;
    pxy[2] = wx + ww - 1;
    pxy[3] = wy + wht - 1;
    vs_clip(vh, 1, pxy);

    vsf_interior(vh, FIS_SOLID);
    vsf_color(vh, 0);
    vr_recfl(vh, pxy);

    vsf_color(vh, 0);
    pxy[0] = wx + 8;
    pxy[1] = wy + 8;
    pxy[2] = wx + ww - 9;
    pxy[3] = wy + 28;
    vr_recfl(vh, pxy);
    vsl_color(vh, 1);
    box[0] = wx + 8; box[1] = wy + 8;
    box[2] = wx + ww - 9; box[3] = wy + 8;
    box[4] = wx + ww - 9; box[5] = wy + 28;
    box[6] = wx + 8; box[7] = wy + 28;
    box[8] = wx + 8; box[9] = wy + 8;
    v_pline(vh, 5, box);

    vst_color(vh, 1);
    v_gtext(vh, wx + 16, wy + 24, "GEMDOS 386 SDK");

    vst_color(vh, 1);
    v_gtext(vh, wx + 12, wy + 52, "Ring 3 GEM demo");
    v_gtext(vh, wx + 12, wy + 70, "AES window + VDI drawing");

    vsl_color(vh, 1);
    box[0] = wx + 4;
    box[1] = wy + 4;
    box[2] = wx + ww - 5;
    box[3] = wy + 4;
    box[4] = wx + ww - 5;
    box[5] = wy + wht - 5;
    box[6] = wx + 4;
    box[7] = wy + wht - 5;
    box[8] = wx + 4;
    box[9] = wy + 4;
    v_pline(vh, 5, box);

    vs_clip(vh, 0, pxy);
    graf_mouse(M_ON, 0);
}

int main(void)
{
    unsigned short cs;
    WORD apid, vh, wh, button;
    WORD wchar, hchar, wbox, hbox;
    WORD work_in[11];
    WORD work_out[57];
    WORD msg[8];
    WORD mx, my, mb, ks, key, br;
    WORD kind;
    int i;
    long events;

    __asm__ volatile ("movw %%cs, %0" : "=r"(cs));
    put("GEMDEMO results\r\n");
    put("CS = 0x");
    puthex(cs);
    put((cs & 3) == 3 ? " (ring 3)" : " (not ring 3)");
    nl();
    line("Mshrink at startup", _shrink_res);
    save_log();

    apid = appl_init();
    line("AES appl_init", apid);
    put("AES version = 0x");
    puthex((unsigned short)aes_global[0]);
    put(" ap_id = ");
    putn(aes_global[2]);
    nl();
    save_log();
    if (apid < 0) {
        put("appl_init failed; GEMDEMO needs to be started from EmuDesk\r\n");
        save_log();
        return 1;
    }

    vh = graf_handle(&wchar, &hchar, &wbox, &hbox);
    line("graf_handle", vh);
    for (i = 0; i < 10; i++)
        work_in[i] = 1;
    work_in[10] = 2;            /* raster coordinates */
    v_opnvwk(work_in, &vh, work_out);
    line("v_opnvwk handle", vh);
    put("workstation ");
    putn(work_out[0] + 1);
    put("x");
    putn(work_out[1] + 1);
    nl();
    save_log();

    kind = NAME | CLOSER | MOVER | INFO;
    wh = wind_create(kind, 40, 40, 360, 180);
    line("wind_create", wh);
    if (wh < 0) {
        put("wind_create failed\r\n");
        save_log();
        v_clsvwk(vh);
        appl_exit();
        return 1;
    }
    line("wind_set name", wind_set_string(wh, WF_NAME, " GEMDEMO "));
    line("wind_set info", wind_set_string(wh, WF_INFO, " GEMDOS 386 C SDK "));

    wind_update(BEG_UPDATE);
    line("wind_open", wind_open(wh, 40, 40, 360, 180));
    draw_window(vh, wh);
    save_log();

    /* Keep the window on screen long enough for a screenshot, or leave
     * early on a key or the closer. */
    events = 0;
    for (i = 0; i < 1; i++) {
        WORD which = evnt_multi(MU_MESAG | MU_KEYBD | MU_TIMER,
                                1, 1, 1,
                                0, 0, 0, 0, 0,
                                0, 0, 0, 0, 0,
                                msg, 8000, 0,
                                &mx, &my, &mb, &ks, &key, &br);
        events = which;
        if (which & MU_MESAG) {
            put("message ");
            putn(msg[0]);
            nl();
            if (msg[0] == WM_REDRAW)
                draw_window(vh, wh);
            if (msg[0] == WM_CLOSED)
                break;
        }
        if (which & MU_KEYBD) {
            put("key 0x");
            puthex((unsigned short)key);
            nl();
            break;
        }
    }
    line("evnt_multi", events);
    save_log();

    button = form_alert(1, "[1][GEMDEMO: window drawn.|Close this alert to return|to the desktop.][ OK ]");
    line("form_alert button", button);
    save_log();

    line("wind_close", wind_close(wh));
    line("wind_delete", wind_delete(wh));
    wind_update(END_UPDATE);
    v_clsvwk(vh);
    put("v_clsvwk done\r\n");
    line("AES appl_exit", appl_exit());
    put("GEMDEMO done\r\n");
    save_log();
    return 0;
}
