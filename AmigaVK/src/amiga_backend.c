#include "internal.h"
#include <proto/exec.h>
#include <proto/graphics.h>
#include <proto/intuition.h>
#include "cgx_minimal.h"
#include <stdlib.h>
#include <string.h>

struct IntuitionBase *IntuitionBase=NULL;
struct GfxBase *GfxBase=NULL;
struct Library *CyberGfxBase=NULL;
typedef struct AVKAmigaPlatform {
 struct Screen *screen; struct Window *window; uint8_t *indexed;
 uint32_t *palette; int closeRequested;
} AVKAmigaPlatform;

/* phase5 CyberGraphX 41.18 m68k ABI. */
static ULONG avkBestCModeIDTagList(struct TagItem *tags){
 register ULONG result __asm("d0"); register void *a6 __asm("a6")=CyberGfxBase;
 register struct TagItem *a0 __asm("a0")=tags;
 __asm volatile("jsr a6@(-0x3c)":"=r"(result):"r"(a6),"r"(a0):"d1","a1","cc","memory");
 return result;
}
static ULONG avkGetCyberIDAttr(ULONG attribute,ULONG mode){
 register ULONG result __asm("d0"); register void *a6 __asm("a6")=CyberGfxBase;
 register ULONG d0 __asm("d0")=attribute; register ULONG d1 __asm("d1")=mode;
 __asm volatile("jsr a6@(-0x66)":"=r"(result):"r"(a6),"r"(d0),"r"(d1):"a0","a1","cc","memory");
 return result;
}
static ULONG avkWritePixelArray(APTR source,UWORD sx,UWORD sy,UWORD modulo,
 struct RastPort *rp,UWORD dx,UWORD dy,UWORD width,UWORD height,UBYTE format){
 register ULONG result __asm("d0"); register void *a6 __asm("a6")=CyberGfxBase;
 register APTR a0 __asm("a0")=source; register UWORD d0 __asm("d0")=sx;
 register UWORD d1 __asm("d1")=sy; register UWORD d2 __asm("d2")=modulo;
 register struct RastPort *a1 __asm("a1")=rp; register UWORD d3 __asm("d3")=dx;
 register UWORD d4 __asm("d4")=dy; register UWORD d5 __asm("d5")=width;
 register UWORD d6 __asm("d6")=height; register UBYTE d7 __asm("d7")=format;
 __asm volatile("jsr a6@(-0x7e)":"=r"(result):"r"(a6),"r"(a0),"r"(d0),"r"(d1),
 "r"(d2),"r"(a1),"r"(d3),"r"(d4),"r"(d5),"r"(d6),"r"(d7):
 "d1","a0","a1","d2","d3","d4","d5","d6","d7","cc","memory");
 return result;
}
static void avkCloseLibraries(void){
 if(CyberGfxBase){CloseLibrary(CyberGfxBase);CyberGfxBase=NULL;}
 if(IntuitionBase){CloseLibrary((struct Library *)IntuitionBase);IntuitionBase=NULL;}
 if(GfxBase){CloseLibrary((struct Library *)GfxBase);GfxBase=NULL;}
}
static int avkOpenLibraries(int rtg){
 GfxBase=(struct GfxBase *)OpenLibrary((CONST_STRPTR)"graphics.library",40);
 IntuitionBase=(struct IntuitionBase *)OpenLibrary((CONST_STRPTR)"intuition.library",39);
 if(!GfxBase||!IntuitionBase){avkSetError("AmigaOS 3.1 graphics v40 and intuition v39 required");avkCloseLibraries();return 0;}
 if(rtg){CyberGfxBase=OpenLibrary((CONST_STRPTR)CYBERGFXNAME,40);
 if(!CyberGfxBase){avkSetError("RTG requires cybergraphics.library v40 or newer");avkCloseLibraries();return 0;}}
 return 1;
}
static int avkOpenWindowAndScreen(AVKSurface *s,ULONG mode,ULONG depth,const char *title){
 AVKAmigaPlatform *p=(AVKAmigaPlatform *)s->platform; if(!title)title="AmigaVK";
 p->screen=OpenScreenTags(NULL,SA_Width,s->width,SA_Height,s->height,SA_Depth,depth,
 SA_DisplayID,mode,SA_Title,(ULONG)title,SA_Quiet,TRUE,SA_ShowTitle,FALSE,TAG_DONE);
 if(!p->screen){avkSetError("OpenScreenTags failed");return 0;}
 p->window=OpenWindowTags(NULL,WA_Left,0,WA_Top,0,WA_Width,s->width,WA_Height,s->height,
 WA_CustomScreen,(ULONG)p->screen,WA_Borderless,TRUE,WA_Backdrop,TRUE,WA_Activate,TRUE,
 WA_RMBTrap,TRUE,WA_NoCareRefresh,TRUE,WA_IDCMP,IDCMP_RAWKEY|IDCMP_VANILLAKEY|IDCMP_CLOSEWINDOW,TAG_DONE);
 if(!p->window){avkSetError("OpenWindowTags failed");return 0;} return 1;
}
static VkResult avkOpenAGA(AVKSurface *s,const VkAmigaSurfaceCreateInfoAMIGAVK *info){
 AVKAmigaPlatform *p; uint32_t i;
 if(!s->width)s->width=320; if(!s->height)s->height=256;
 if(s->width!=320||(s->height!=256&&s->height!=200)){avkSetError("AGA supports 320x256 or 320x200");return VK_ERROR_INITIALIZATION_FAILED;}
 if(!avkOpenLibraries(0))return VK_ERROR_INITIALIZATION_FAILED;
 p=(AVKAmigaPlatform *)calloc(1,sizeof(*p));s->platform=p;
 if(!p){avkCloseLibraries();return VK_ERROR_OUT_OF_HOST_MEMORY;}
 p->indexed=(uint8_t *)malloc(s->width*s->height);
 p->palette=(uint32_t *)malloc((256U*3U+2U)*sizeof(uint32_t));
 if(!p->indexed||!p->palette)return VK_ERROR_OUT_OF_HOST_MEMORY;
 if(!avkOpenWindowAndScreen(s,LORES_KEY,8,info->pTitle))return VK_ERROR_INITIALIZATION_FAILED;
 p->palette[0]=256UL<<16;
 for(i=0;i<256;++i){uint32_t r=(i>>5)&7,g=(i>>2)&7,b=i&3;
 p->palette[1+i*3]=((r*255U+3U)/7U)<<24;
 p->palette[2+i*3]=((g*255U+3U)/7U)<<24;
 p->palette[3+i*3]=((b*255U+1U)/3U)<<24;}
 p->palette[1+256*3]=0;LoadRGB32(&p->screen->ViewPort,(ULONG *)p->palette);
 return VK_SUCCESS;
}
static VkResult avkOpenRTG(AVKSurface *s,const VkAmigaSurfaceCreateInfoAMIGAVK *info){
 AVKAmigaPlatform *p;struct TagItem tags[4];ULONG mode,depth,w,h;
 if(!s->width)s->width=640;if(!s->height)s->height=480;
 if(s->width<320||s->height<200||s->width>4096||s->height>4096||s->width>16383){
 avkSetError("invalid RTG dimensions");return VK_ERROR_INITIALIZATION_FAILED;}
 if(!avkOpenLibraries(1))return VK_ERROR_INITIALIZATION_FAILED;
 tags[0].ti_Tag=CYBRBIDTG_NominalWidth;tags[0].ti_Data=s->width;
 tags[1].ti_Tag=CYBRBIDTG_NominalHeight;tags[1].ti_Data=s->height;
 tags[2].ti_Tag=CYBRBIDTG_Depth;tags[2].ti_Data=32;tags[3].ti_Tag=TAG_DONE;tags[3].ti_Data=0;
 mode=avkBestCModeIDTagList(tags);
 if(mode==(ULONG)INVALID_ID){tags[2].ti_Data=16;mode=avkBestCModeIDTagList(tags);}
 if(mode==(ULONG)INVALID_ID){avkSetError("no suitable CyberGraphX mode");return VK_ERROR_EXTENSION_NOT_PRESENT;}
 w=avkGetCyberIDAttr(CYBRIDATTR_WIDTH,mode);h=avkGetCyberIDAttr(CYBRIDATTR_HEIGHT,mode);
 depth=avkGetCyberIDAttr(CYBRIDATTR_DEPTH,mode);
 if(w!=s->width||h!=s->height||w*4UL>65535UL||depth<16){
 avkSetError("CyberGraphX did not provide exact true-colour mode");return VK_ERROR_INITIALIZATION_FAILED;}
 p=(AVKAmigaPlatform *)calloc(1,sizeof(*p));s->platform=p;
 if(!p){avkCloseLibraries();return VK_ERROR_OUT_OF_HOST_MEMORY;}
 if(!avkOpenWindowAndScreen(s,mode,depth,info->pTitle))return VK_ERROR_INITIALIZATION_FAILED;
 return VK_SUCCESS;
}
static VkResult avkAmigaPresent(AVKSurface *s){
 AVKAmigaPlatform *p=(AVKAmigaPlatform *)s->platform;uint32_t count,i;
 if(!p||!p->window)return VK_ERROR_SURFACE_LOST_KHR;
 if(s->backend==VK_AMIGA_BACKEND_RTG_AMIGAVK){
 (void)avkWritePixelArray(s->pixels,0,0,(UWORD)s->pitch,p->window->RPort,0,0,
 (UWORD)s->width,(UWORD)s->height,RECTFMT_ARGB);
 }else{count=s->width*s->height;for(i=0;i<count;++i){uint32_t c=s->pixels[i];
 p->indexed[i]=(uint8_t)((c&0x00e00000UL)>>16)|(uint8_t)((c&0x0000e000UL)>>11)|(uint8_t)((c&0xc0UL)>>6);}
 WriteChunkyPixels(p->window->RPort,0,0,s->width-1,s->height-1,(UBYTE *)p->indexed,(LONG)s->width);}
 WaitTOF();return VK_SUCCESS;
}
static VkBool32 avkAmigaShouldClose(AVKSurface *s){
 AVKAmigaPlatform *p=(AVKAmigaPlatform *)s->platform;struct IntuiMessage *m;
 if(!p||!p->window)return VK_TRUE;
 while((m=(struct IntuiMessage *)GetMsg(p->window->UserPort))){ULONG c=m->Class;UWORD code=m->Code;
 ReplyMsg((struct Message *)m);if(c==IDCMP_CLOSEWINDOW||(c==IDCMP_RAWKEY&&code==0x45)||(c==IDCMP_VANILLAKEY&&code==27))p->closeRequested=1;}
 return p->closeRequested?VK_TRUE:VK_FALSE;
}
static void avkAmigaDestroy(AVKSurface *s){
 AVKAmigaPlatform *p=(AVKAmigaPlatform *)s->platform;
 if(p){if(p->window)CloseWindow(p->window);if(p->screen)CloseScreen(p->screen);
 free(p->indexed);free(p->palette);free(p);s->platform=NULL;}avkCloseLibraries();
}
VkResult avkPlatformCreateSurface(AVKSurface *s,const VkAmigaSurfaceCreateInfoAMIGAVK *info){
 VkResult r;if(info->pNext){avkSetError("surface pNext unsupported");return VK_ERROR_EXTENSION_NOT_PRESENT;}
 if(s->backend==VK_AMIGA_BACKEND_AUTO_AMIGAVK){CyberGfxBase=OpenLibrary((CONST_STRPTR)CYBERGFXNAME,40);
 if(CyberGfxBase){CloseLibrary(CyberGfxBase);CyberGfxBase=NULL;s->backend=VK_AMIGA_BACKEND_RTG_AMIGAVK;}
 else s->backend=VK_AMIGA_BACKEND_AGA_AMIGAVK;}
 if(s->backend==VK_AMIGA_BACKEND_RTG_AMIGAVK)r=avkOpenRTG(s,info);
 else if(s->backend==VK_AMIGA_BACKEND_AGA_AMIGAVK)r=avkOpenAGA(s,info);
 else{avkSetError("Amiga build supports AUTO, AGA and RTG");return VK_ERROR_FEATURE_NOT_PRESENT;}
 if(r!=VK_SUCCESS){if(s->platform)avkAmigaDestroy(s);else avkCloseLibraries();return r;}
 s->present=avkAmigaPresent;s->destroyPlatform=avkAmigaDestroy;s->shouldClose=avkAmigaShouldClose;
 return VK_SUCCESS;
}
