#include "internal.h"
#include <math.h>

uint8_t avkClampByte(float value)
{
    if (!(value > 0.0f)) return 0;
    if (value >= 1.0f) return 255;
    return (uint8_t)(value * 255.0f + 0.5f);
}
static float avkEdge(float ax,float ay,float bx,float by,float px,float py)
{ return (px-ax)*(by-ay)-(py-ay)*(bx-ax); }
static float avkMin3(float a,float b,float c) { float v=a<b?a:b; return v<c?v:c; }
static float avkMax3(float a,float b,float c) { float v=a>b?a:b; return v>c?v:c; }

VkResult avkRasterizeTriangle(AVKSurface *surface,const AVKPipeline *pipeline,
 const float v[18],const VkViewport *viewport,const VkRect2D *scissor)
{
 float x0,y0,x1,y1,x2,y2,area,minX,minY,maxX,maxY;
 int32_t left,top,right,bottom,sLeft,sTop,sRight,sBottom,x,y;
 int front;
 if (!surface || !surface->pixels || !pipeline || !v || !viewport || !scissor ||
     viewport->width<=0.0f || viewport->height<=0.0f ||
     viewport->minDepth!=0.0f || viewport->maxDepth!=1.0f)
  return VK_ERROR_INITIALIZATION_FAILED;
 x0=viewport->x+(v[0]+1.0f)*0.5f*viewport->width;
 y0=viewport->y+(v[1]+1.0f)*0.5f*viewport->height;
 x1=viewport->x+(v[6]+1.0f)*0.5f*viewport->width;
 y1=viewport->y+(v[7]+1.0f)*0.5f*viewport->height;
 x2=viewport->x+(v[12]+1.0f)*0.5f*viewport->width;
 y2=viewport->y+(v[13]+1.0f)*0.5f*viewport->height;
 area=avkEdge(x0,y0,x1,y1,x2,y2);
 if (area==0.0f || area!=area) return VK_SUCCESS;
 front=pipeline->frontFace==VK_FRONT_FACE_COUNTER_CLOCKWISE?area<0.0f:area>0.0f;
 if ((pipeline->cullMode==VK_CULL_MODE_BACK_BIT&&!front)||
     (pipeline->cullMode==VK_CULL_MODE_FRONT_BIT&&front)) return VK_SUCCESS;
 sLeft=scissor->offset.x; sTop=scissor->offset.y;
 sRight=sLeft+(int32_t)scissor->extent.width;
 sBottom=sTop+(int32_t)scissor->extent.height;
 if(sLeft<0)sLeft=0; if(sTop<0)sTop=0;
 if(sRight>(int32_t)surface->width)sRight=(int32_t)surface->width;
 if(sBottom>(int32_t)surface->height)sBottom=(int32_t)surface->height;
 if(sRight<=sLeft||sBottom<=sTop)return VK_SUCCESS;
 minX=avkMax3(avkMin3(x0,x1,x2),(float)sLeft,0.0f);
 minY=avkMax3(avkMin3(y0,y1,y2),(float)sTop,0.0f);
 maxX=avkMin3(avkMax3(x0,x1,x2),(float)sRight,(float)surface->width);
 maxY=avkMin3(avkMax3(y0,y1,y2),(float)sBottom,(float)surface->height);
 left=(int32_t)minX; top=(int32_t)minY; right=(int32_t)maxX; bottom=(int32_t)maxY;
 if((float)left<minX)++left; if((float)top<minY)++top;
 for(y=top;y<bottom;++y){
  float py=(float)y+0.5f;
  uint32_t *row=surface->pixels+(uint32_t)y*surface->width;
  for(x=left;x<right;++x){
   float px=(float)x+0.5f;
   float w0=avkEdge(x1,y1,x2,y2,px,py);
   float w1=avkEdge(x2,y2,x0,y0,px,py);
   float w2=avkEdge(x0,y0,x1,y1,px,py);
   int inside=area>0.0f?(w0>=0.0f&&w1>=0.0f&&w2>=0.0f):(w0<=0.0f&&w1<=0.0f&&w2<=0.0f);
   if(inside){
    float inv=1.0f/area,b0=w0*inv,b1=w1*inv,b2=w2*inv;
    float r=b0*v[2]+b1*v[8]+b2*v[14];
    float g=b0*v[3]+b1*v[9]+b2*v[15];
    float b=b0*v[4]+b1*v[10]+b2*v[16];
    float a=b0*v[5]+b1*v[11]+b2*v[17];
    row[x]=((uint32_t)avkClampByte(a)<<24)|((uint32_t)avkClampByte(r)<<16)|
           ((uint32_t)avkClampByte(g)<<8)|(uint32_t)avkClampByte(b);
   }
  }
 }
 return VK_SUCCESS;
}
