/* SPDX-FileCopyrightText: 2026 Sergio Ayala
 * SPDX-License-Identifier: GPL-3.0-or-later */
/* Soporte de sistema para FatFs.
 *
 * Con FF_USE_LFN = 3, FatFs pide el buffer de nombre largo por ff_memalloc.
 * Aquí NO hay heap ni lo queremos: un firmware con malloc es un firmware que
 * se fragmenta y falla tarde, de forma difícil de reproducir.
 *
 * Se sirve un único buffer estático. Vale porque sólo hay un volumen y las
 * operaciones son secuenciales: nunca hay dos peticiones vivas a la vez.
 */
#include "ff.h"

#if FF_USE_LFN == 3

static unsigned char lfn_buf[(FF_MAX_LFN + 1) * 2 + 16];
static int lfn_taken;

void *ff_memalloc(UINT msize)
{
    if (msize > sizeof lfn_buf || lfn_taken) return 0;
    lfn_taken = 1;
    return lfn_buf;
}

void ff_memfree(void *mblock)
{
    if (mblock == (void *)lfn_buf) lfn_taken = 0;
}

#endif
