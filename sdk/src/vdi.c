/*
 * vdi.c - VDI bindings for the GEMDOS 386 port.
 *
 * contrl[] layout (same as Atari VDI):
 *   contrl[0] opcode
 *   contrl[1] number of input vertices (ptsin pairs)
 *   contrl[2] number of output vertices
 *   contrl[3] intin count
 *   contrl[4] intout count
 *   contrl[5] sub-opcode
 *   contrl[6] workstation handle
 * The call is int 0x33 with eax = 115 and edx = pointer to the VDIPB.
 */
#include <gem.h>

WORD vdi_contrl[12];
WORD vdi_intin[256];
WORD vdi_ptsin[256];
WORD vdi_intout[128];
WORD vdi_ptsout[128];

WORD *contrl = vdi_contrl;
WORD *intin  = vdi_intin;
WORD *ptsin  = vdi_ptsin;
WORD *intout = vdi_intout;
WORD *ptsout = vdi_ptsout;

static VDIPB pb = {
    vdi_contrl, vdi_intin, vdi_ptsin, vdi_intout, vdi_ptsout
};
VDIPB *vdi_pb = &pb;

static void vdi_call(WORD handle, WORD opcode, WORD nptsin, WORD nintin)
{
    pb.contrl = vdi_contrl;
    pb.intin = vdi_intin;
    pb.ptsin = vdi_ptsin;
    pb.intout = vdi_intout;
    pb.ptsout = vdi_ptsout;
    vdi_contrl[0] = opcode;
    vdi_contrl[1] = nptsin;
    vdi_contrl[3] = nintin;
    vdi_contrl[5] = 0;
    vdi_contrl[6] = handle;
    trap2_gem(115, &pb);
}

void v_opnvwk(WORD *work_in, WORD *handle, WORD *work_out)
{
    int i;
    for (i = 0; i < 11; i++)
        vdi_intin[i] = work_in[i];
    vdi_call(*handle, 100, 0, 11);
    *handle = vdi_contrl[6];
    for (i = 0; i < 45; i++)
        work_out[i] = vdi_intout[i];
    for (i = 0; i < 12; i++)
        work_out[45 + i] = vdi_ptsout[i];
}

void v_clsvwk(WORD handle)
{
    vdi_call(handle, 101, 0, 0);
}

void v_clrwk(WORD handle)
{
    vdi_call(handle, 3, 0, 0);
}

void v_gtext(WORD handle, WORD x, WORD y, const char *str)
{
    int i = 0;
    vdi_ptsin[0] = x;
    vdi_ptsin[1] = y;
    while (str[i] && i < 255) {
        vdi_intin[i] = (WORD)(unsigned char)str[i];
        i++;
    }
    vdi_call(handle, 8, 1, (WORD)i);
}

WORD vswr_mode(WORD handle, WORD mode)
{
    vdi_intin[0] = mode;
    vdi_call(handle, 32, 0, 1);
    return vdi_intout[0];
}

WORD vsl_color(WORD handle, WORD color)
{
    vdi_intin[0] = color;
    vdi_call(handle, 17, 0, 1);
    return vdi_intout[0];
}

WORD vst_color(WORD handle, WORD color)
{
    vdi_intin[0] = color;
    vdi_call(handle, 22, 0, 1);
    return vdi_intout[0];
}

WORD vsf_interior(WORD handle, WORD style)
{
    vdi_intin[0] = style;
    vdi_call(handle, 23, 0, 1);
    return vdi_intout[0];
}

WORD vsf_style(WORD handle, WORD style)
{
    vdi_intin[0] = style;
    vdi_call(handle, 24, 0, 1);
    return vdi_intout[0];
}

WORD vsf_color(WORD handle, WORD color)
{
    vdi_intin[0] = color;
    vdi_call(handle, 25, 0, 1);
    return vdi_intout[0];
}

void vr_recfl(WORD handle, WORD *pxy)
{
    vdi_ptsin[0] = pxy[0];
    vdi_ptsin[1] = pxy[1];
    vdi_ptsin[2] = pxy[2];
    vdi_ptsin[3] = pxy[3];
    vdi_call(handle, 114, 2, 0);
}

void v_pline(WORD handle, WORD count, WORD *pxy)
{
    int i;
    if (count < 0)
        count = 0;
    if (count > 128)
        count = 128;
    for (i = 0; i < count * 2; i++)
        vdi_ptsin[i] = pxy[i];
    vdi_call(handle, 6, count, 0);
}

void vs_clip(WORD handle, WORD clip_flag, WORD *pxy)
{
    vdi_intin[0] = clip_flag;
    if (pxy) {
        vdi_ptsin[0] = pxy[0];
        vdi_ptsin[1] = pxy[1];
        vdi_ptsin[2] = pxy[2];
        vdi_ptsin[3] = pxy[3];
    }
    vdi_call(handle, 129, 2, 1);
}
