#ifndef AMIGAVK_CGX_MINIMAL_H
#define AMIGAVK_CGX_MINIMAL_H

/* Functional CyberGraphX 41.18 ABI constants used by AmigaVK.
 * Reference: phase5 CyberGraphX SDK, cybergraphics.h and autodocs. */
#define CYBERGFXNAME "cybergraphics.library"
#define CYBRIDATTR_WIDTH  (0x80000002UL)
#define CYBRIDATTR_HEIGHT (0x80000003UL)
#define CYBRIDATTR_DEPTH  (0x80000004UL)
#define CYBRBIDTG_TB          (TAG_USER + 0x50000)
#define CYBRBIDTG_Depth         (CYBRBIDTG_TB + 0)
#define CYBRBIDTG_NominalWidth  (CYBRBIDTG_TB + 1)
#define CYBRBIDTG_NominalHeight (CYBRBIDTG_TB + 2)
#define RECTFMT_ARGB 2UL

#endif
