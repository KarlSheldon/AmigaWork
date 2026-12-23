#include "internal.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static char lastError[256];
void avkSetError(const char *f,...){va_list a;va_start(a,f);vsnprintf(lastError,sizeof(lastError),f,a);va_end(a);}
VKAPI_ATTR const char *VKAPI_CALL vkGetAmigaLastErrorAMIGAVK(void){return lastError;}
static int noAlloc(const VkAllocationCallbacks *a){if(a){avkSetError("custom allocators unsupported");return 1;}return 0;}
static void *alloc0(size_t n){return calloc(1,n);}
#define DEV(d) ((AVKDevice *)(d))
#define OKDEV(d) ((d)&&DEV(d)->magic==AVK_MAGIC_DEVICE)
VKAPI_ATTR VkResult VKAPI_CALL vkCreateInstance(const VkInstanceCreateInfo *ci,const VkAllocationCallbacks *a,VkInstance *out){
 AVKInstance *in;uint32_t api=0,i;lastError[0]=0;
 if(!ci||!out||ci->sType!=VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO)return VK_ERROR_INITIALIZATION_FAILED;
 if(noAlloc(a))return VK_ERROR_FEATURE_NOT_PRESENT;if(ci->enabledLayerCount)return VK_ERROR_LAYER_NOT_PRESENT;
 for(i=0;i<ci->enabledExtensionCount;i++)if(!ci->ppEnabledExtensionNames||!ci->ppEnabledExtensionNames[i]||strcmp(ci->ppEnabledExtensionNames[i],VK_AMIGAVK_AMIGA_SURFACE_EXTENSION_NAME))return VK_ERROR_EXTENSION_NOT_PRESENT;
 if(ci->pApplicationInfo)api=ci->pApplicationInfo->apiVersion;
 if((api&&VK_API_VERSION_MAJOR(api)==1&&VK_API_VERSION_MINOR(api)!=0)||VK_API_VERSION_MAJOR(api)>1)return VK_ERROR_INCOMPATIBLE_DRIVER;
 in=alloc0(sizeof(*in));if(!in)return VK_ERROR_OUT_OF_HOST_MEMORY;in->magic=AVK_MAGIC_INSTANCE;in->physical.magic=AVK_MAGIC_PHYSICAL;in->physical.instance=in;*out=(VkInstance)in;return VK_SUCCESS;
}
VKAPI_ATTR void VKAPI_CALL vkDestroyInstance(VkInstance h,const VkAllocationCallbacks *a){AVKInstance *p=(AVKInstance *)h;(void)a;if(p&&p->magic==AVK_MAGIC_INSTANCE){p->magic=0;free(p);}}
VKAPI_ATTR VkResult VKAPI_CALL vkEnumerateInstanceExtensionProperties(const char *layer,uint32_t *n,VkExtensionProperties *p){
 if(layer||!n)return VK_ERROR_LAYER_NOT_PRESENT;if(!p){*n=1;return VK_SUCCESS;}if(!*n)return VK_INCOMPLETE;
 memset(p,0,sizeof(*p));strncpy(p[0].extensionName,VK_AMIGAVK_AMIGA_SURFACE_EXTENSION_NAME,VK_MAX_EXTENSION_NAME_SIZE-1);p[0].specVersion=1;
 if(*n>1){*n=1;return VK_SUCCESS;}return VK_SUCCESS;
}
VKAPI_ATTR VkResult VKAPI_CALL vkEnumeratePhysicalDevices(VkInstance h,uint32_t *n,VkPhysicalDevice *out){AVKInstance *in=(AVKInstance *)h;
 if(!in||in->magic!=AVK_MAGIC_INSTANCE||!n)return VK_ERROR_INITIALIZATION_FAILED;if(!out){*n=1;return VK_SUCCESS;}if(!*n)return VK_INCOMPLETE;
 out[0]=(VkPhysicalDevice)&in->physical;if(*n>1)*n=1;return VK_SUCCESS;}
VKAPI_ATTR void VKAPI_CALL vkGetPhysicalDeviceProperties(VkPhysicalDevice h,VkPhysicalDeviceProperties *p){(void)h;if(!p)return;memset(p,0,sizeof(*p));
 p->apiVersion=VK_API_VERSION_1_0;p->driverVersion=VK_MAKE_VERSION(0,1,0);p->vendorID=0x414d474b;p->deviceID=1;p->deviceType=VK_PHYSICAL_DEVICE_TYPE_CPU;
 strncpy(p->deviceName,"AmigaVK 68060 software rasterizer",VK_MAX_PHYSICAL_DEVICE_NAME_SIZE-1);p->pipelineCacheUUID[0]='A';p->pipelineCacheUUID[1]='V';p->pipelineCacheUUID[2]='K';p->pipelineCacheUUID[3]=1;
 p->limits.maxImageDimension2D=4096;p->limits.maxViewportDimensions[0]=4096;p->limits.maxViewportDimensions[1]=4096;p->limits.viewportBoundsRange[1]=4096.0f;
 p->limits.minMemoryMapAlignment=4;p->limits.minTexelBufferOffsetAlignment=4;p->limits.minUniformBufferOffsetAlignment=4;p->limits.minStorageBufferOffsetAlignment=4;
 p->limits.maxMemoryAllocationCount=4096;p->limits.nonCoherentAtomSize=1;}
VKAPI_ATTR void VKAPI_CALL vkGetPhysicalDeviceFeatures(VkPhysicalDevice h,VkPhysicalDeviceFeatures *f){(void)h;if(f)memset(f,0,sizeof(*f));}
VKAPI_ATTR void VKAPI_CALL vkGetPhysicalDeviceMemoryProperties(VkPhysicalDevice h,VkPhysicalDeviceMemoryProperties *p){(void)h;if(!p)return;memset(p,0,sizeof(*p));p->memoryTypeCount=1;
 p->memoryTypes[0].propertyFlags=VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT|VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
 p->memoryHeapCount=1;p->memoryHeaps[0].size=64U*1024U*1024U;p->memoryHeaps[0].flags=VK_MEMORY_HEAP_DEVICE_LOCAL_BIT;}
VKAPI_ATTR void VKAPI_CALL vkGetPhysicalDeviceQueueFamilyProperties(VkPhysicalDevice h,uint32_t *n,VkQueueFamilyProperties *p){(void)h;if(!n)return;if(!p){*n=1;return;}if(!*n)return;
 memset(p,0,sizeof(*p));p[0].queueFlags=VK_QUEUE_GRAPHICS_BIT|VK_QUEUE_TRANSFER_BIT;p[0].queueCount=1;p[0].minImageTransferGranularity.width=1;p[0].minImageTransferGranularity.height=1;p[0].minImageTransferGranularity.depth=1;*n=1;}
VKAPI_ATTR VkResult VKAPI_CALL vkEnumerateDeviceExtensionProperties(VkPhysicalDevice h,const char *l,uint32_t *n,VkExtensionProperties *p){(void)h;(void)l;(void)p;if(n)*n=0;return n?VK_SUCCESS:VK_ERROR_INITIALIZATION_FAILED;}
VKAPI_ATTR VkResult VKAPI_CALL vkCreateDevice(VkPhysicalDevice h,const VkDeviceCreateInfo *ci,const VkAllocationCallbacks *a,VkDevice *out){
 AVKPhysicalDevice *pd=(AVKPhysicalDevice *)h;AVKDevice *d;uint32_t i;const VkBool32 *f;
 if(!pd||pd->magic!=AVK_MAGIC_PHYSICAL||!ci||!out||ci->sType!=VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO)return VK_ERROR_INITIALIZATION_FAILED;
 if(noAlloc(a))return VK_ERROR_FEATURE_NOT_PRESENT;if(ci->enabledLayerCount||ci->enabledExtensionCount)return VK_ERROR_EXTENSION_NOT_PRESENT;
 if(ci->queueCreateInfoCount!=1||!ci->pQueueCreateInfos||ci->pQueueCreateInfos[0].queueFamilyIndex||ci->pQueueCreateInfos[0].queueCount!=1)return VK_ERROR_FEATURE_NOT_PRESENT;
 if(ci->pEnabledFeatures){f=(const VkBool32 *)ci->pEnabledFeatures;for(i=0;i<sizeof(VkPhysicalDeviceFeatures)/sizeof(VkBool32);i++)if(f[i])return VK_ERROR_FEATURE_NOT_PRESENT;}
 d=alloc0(sizeof(*d));if(!d)return VK_ERROR_OUT_OF_HOST_MEMORY;d->magic=AVK_MAGIC_DEVICE;d->instance=pd->instance;d->queue.magic=AVK_MAGIC_QUEUE;d->queue.device=d;*out=(VkDevice)d;return VK_SUCCESS;
}
VKAPI_ATTR void VKAPI_CALL vkDestroyDevice(VkDevice h,const VkAllocationCallbacks *a){AVKDevice *d=DEV(h);(void)a;if(OKDEV(d)){d->queue.magic=0;d->magic=0;free(d);}}
VKAPI_ATTR void VKAPI_CALL vkGetDeviceQueue(VkDevice h,uint32_t family,uint32_t index,VkQueue *q){AVKDevice *d=DEV(h);if(!q)return;*q=VK_NULL_HANDLE;if(OKDEV(d)&&!family&&!index)*q=(VkQueue)&d->queue;}
VKAPI_ATTR VkResult VKAPI_CALL vkDeviceWaitIdle(VkDevice h){return OKDEV(h)?VK_SUCCESS:VK_ERROR_DEVICE_LOST;}
VKAPI_ATTR VkResult VKAPI_CALL vkQueueWaitIdle(VkQueue h){AVKQueue *q=(AVKQueue *)h;return q&&q->magic==AVK_MAGIC_QUEUE?VK_SUCCESS:VK_ERROR_DEVICE_LOST;}
VKAPI_ATTR VkResult VKAPI_CALL vkCreateBuffer(VkDevice h,const VkBufferCreateInfo *ci,const VkAllocationCallbacks *a,VkBuffer *out){
 AVKDevice *d=DEV(h);AVKBuffer *b;if(!OKDEV(d)||!ci||!out||ci->sType!=VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO)return VK_ERROR_INITIALIZATION_FAILED;
 if(noAlloc(a))return VK_ERROR_FEATURE_NOT_PRESENT;if(ci->flags||ci->sharingMode!=VK_SHARING_MODE_EXCLUSIVE||!(ci->usage&VK_BUFFER_USAGE_VERTEX_BUFFER_BIT)||!ci->size||ci->size>64U*1024U*1024U)return VK_ERROR_FEATURE_NOT_PRESENT;
 b=alloc0(sizeof(*b));if(!b)return VK_ERROR_OUT_OF_HOST_MEMORY;b->magic=AVK_MAGIC_BUFFER;b->device=d;b->size=(uint32_t)ci->size;*out=(VkBuffer)AVK_HANDLE(b);return VK_SUCCESS;}
VKAPI_ATTR void VKAPI_CALL vkDestroyBuffer(VkDevice h,VkBuffer x,const VkAllocationCallbacks *a){AVKBuffer *b;(void)h;(void)a;if(x==VK_NULL_HANDLE)return;b=AVK_OBJECT(x,AVKBuffer);if(b&&b->magic==AVK_MAGIC_BUFFER){b->magic=0;free(b);}}
VKAPI_ATTR void VKAPI_CALL vkGetBufferMemoryRequirements(VkDevice h,VkBuffer x,VkMemoryRequirements *r){AVKBuffer *b=AVK_OBJECT(x,AVKBuffer);(void)h;if(!r)return;memset(r,0,sizeof(*r));if(b&&b->magic==AVK_MAGIC_BUFFER){r->size=b->size;r->alignment=4;r->memoryTypeBits=1;}}
VKAPI_ATTR VkResult VKAPI_CALL vkAllocateMemory(VkDevice h,const VkMemoryAllocateInfo *ai,const VkAllocationCallbacks *a,VkDeviceMemory *out){
 AVKDevice *d=DEV(h);AVKMemory *m;if(!OKDEV(d)||!ai||!out||ai->sType!=VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO)return VK_ERROR_INITIALIZATION_FAILED;
 if(noAlloc(a))return VK_ERROR_FEATURE_NOT_PRESENT;if(ai->memoryTypeIndex||!ai->allocationSize||ai->allocationSize>64U*1024U*1024U)return VK_ERROR_FEATURE_NOT_PRESENT;
 m=alloc0(sizeof(*m));if(!m)return VK_ERROR_OUT_OF_HOST_MEMORY;m->data=alloc0((size_t)ai->allocationSize);if(!m->data){free(m);return VK_ERROR_OUT_OF_HOST_MEMORY;}
 m->magic=AVK_MAGIC_MEMORY;m->device=d;m->size=(uint32_t)ai->allocationSize;*out=(VkDeviceMemory)AVK_HANDLE(m);return VK_SUCCESS;}
VKAPI_ATTR void VKAPI_CALL vkFreeMemory(VkDevice h,VkDeviceMemory x,const VkAllocationCallbacks *a){AVKMemory *m;(void)h;(void)a;if(x==VK_NULL_HANDLE)return;m=AVK_OBJECT(x,AVKMemory);if(m&&m->magic==AVK_MAGIC_MEMORY){m->magic=0;free(m->data);free(m);}}
VKAPI_ATTR VkResult VKAPI_CALL vkBindBufferMemory(VkDevice h,VkBuffer x,VkDeviceMemory y,VkDeviceSize off){AVKBuffer *b=AVK_OBJECT(x,AVKBuffer);AVKMemory *m=AVK_OBJECT(y,AVKMemory);(void)h;
 if(!b||b->magic!=AVK_MAGIC_BUFFER||!m||m->magic!=AVK_MAGIC_MEMORY||b->device!=m->device)return VK_ERROR_INITIALIZATION_FAILED;
 if(b->memory||(off&3)||off>m->size||b->size>m->size-(uint32_t)off)return VK_ERROR_INITIALIZATION_FAILED;b->memory=m;b->memoryOffset=(uint32_t)off;return VK_SUCCESS;}
VKAPI_ATTR VkResult VKAPI_CALL vkMapMemory(VkDevice h,VkDeviceMemory x,VkDeviceSize off,VkDeviceSize size,VkMemoryMapFlags flags,void **out){AVKMemory *m=AVK_OBJECT(x,AVKMemory);(void)h;
 if(!m||m->magic!=AVK_MAGIC_MEMORY||!out||flags||off>m->size||(size!=VK_WHOLE_SIZE&&size>(VkDeviceSize)m->size-off))return VK_ERROR_MEMORY_MAP_FAILED;*out=m->data+(uint32_t)off;return VK_SUCCESS;}
VKAPI_ATTR void VKAPI_CALL vkUnmapMemory(VkDevice h,VkDeviceMemory x){(void)h;(void)x;}
VKAPI_ATTR VkResult VKAPI_CALL vkCreateAmigaPipelineAMIGAVK(VkDevice h,const VkAmigaPipelineCreateInfoAMIGAVK *ci,const VkAllocationCallbacks *a,VkPipeline *out){
 AVKDevice *d=DEV(h);AVKPipeline *p;if(!OKDEV(d)||!ci||!out||ci->sType!=VK_STRUCTURE_TYPE_AMIGA_PIPELINE_CREATE_INFO_AMIGAVK)return VK_ERROR_INITIALIZATION_FAILED;
 if(noAlloc(a))return VK_ERROR_FEATURE_NOT_PRESENT;if(ci->pNext||ci->topology!=VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST||
 (ci->cullMode!=VK_CULL_MODE_NONE&&ci->cullMode!=VK_CULL_MODE_FRONT_BIT&&ci->cullMode!=VK_CULL_MODE_BACK_BIT)||
 (ci->frontFace!=VK_FRONT_FACE_COUNTER_CLOCKWISE&&ci->frontFace!=VK_FRONT_FACE_CLOCKWISE))return VK_ERROR_FEATURE_NOT_PRESENT;
 p=alloc0(sizeof(*p));if(!p)return VK_ERROR_OUT_OF_HOST_MEMORY;p->magic=AVK_MAGIC_PIPELINE;p->device=d;p->topology=ci->topology;p->cullMode=ci->cullMode;p->frontFace=ci->frontFace;*out=(VkPipeline)AVK_HANDLE(p);return VK_SUCCESS;}
VKAPI_ATTR void VKAPI_CALL vkDestroyPipeline(VkDevice h,VkPipeline x,const VkAllocationCallbacks *a){AVKPipeline *p;(void)h;(void)a;if(x==VK_NULL_HANDLE)return;p=AVK_OBJECT(x,AVKPipeline);if(p&&p->magic==AVK_MAGIC_PIPELINE){p->magic=0;free(p);}}
VKAPI_ATTR VkResult VKAPI_CALL vkCreateCommandPool(VkDevice h,const VkCommandPoolCreateInfo *ci,const VkAllocationCallbacks *a,VkCommandPool *out){
 AVKDevice *d=DEV(h);AVKCommandPool *p;if(!OKDEV(d)||!ci||!out||ci->sType!=VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO)return VK_ERROR_INITIALIZATION_FAILED;if(noAlloc(a))return VK_ERROR_FEATURE_NOT_PRESENT;
 if(ci->queueFamilyIndex||(ci->flags&~(VK_COMMAND_POOL_CREATE_TRANSIENT_BIT|VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT)))return VK_ERROR_FEATURE_NOT_PRESENT;
 p=alloc0(sizeof(*p));if(!p)return VK_ERROR_OUT_OF_HOST_MEMORY;p->magic=AVK_MAGIC_POOL;p->device=d;*out=(VkCommandPool)AVK_HANDLE(p);return VK_SUCCESS;}
VKAPI_ATTR void VKAPI_CALL vkDestroyCommandPool(VkDevice h,VkCommandPool x,const VkAllocationCallbacks *a){AVKCommandPool *p;(void)h;(void)a;if(x==VK_NULL_HANDLE)return;p=AVK_OBJECT(x,AVKCommandPool);if(p&&p->magic==AVK_MAGIC_POOL){p->magic=0;free(p);}}
VKAPI_ATTR VkResult VKAPI_CALL vkAllocateCommandBuffers(VkDevice h,const VkCommandBufferAllocateInfo *ai,VkCommandBuffer *out){
 AVKDevice *d=DEV(h);AVKCommandPool *p;AVKCommandBuffer *c;uint32_t i;if(!OKDEV(d)||!ai||!out||ai->sType!=VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO)return VK_ERROR_INITIALIZATION_FAILED;
 p=AVK_OBJECT(ai->commandPool,AVKCommandPool);if(!p||p->magic!=AVK_MAGIC_POOL||p->device!=d||ai->level!=VK_COMMAND_BUFFER_LEVEL_PRIMARY)return VK_ERROR_FEATURE_NOT_PRESENT;
 for(i=0;i<ai->commandBufferCount;i++){c=alloc0(sizeof(*c));if(!c){while(i){--i;c=(AVKCommandBuffer *)out[i];c->magic=0;free(c->commands);free(c);out[i]=VK_NULL_HANDLE;}return VK_ERROR_OUT_OF_HOST_MEMORY;}
 c->magic=AVK_MAGIC_COMMAND;c->pool=p;out[i]=(VkCommandBuffer)c;}return VK_SUCCESS;}
VKAPI_ATTR void VKAPI_CALL vkFreeCommandBuffers(VkDevice h,VkCommandPool p,uint32_t n,const VkCommandBuffer *a){uint32_t i;AVKCommandBuffer *c;(void)h;(void)p;if(!a)return;
 for(i=0;i<n;i++){c=(AVKCommandBuffer *)a[i];if(c&&c->magic==AVK_MAGIC_COMMAND){c->magic=0;free(c->commands);free(c);}}}
VKAPI_ATTR VkResult VKAPI_CALL vkResetCommandBuffer(VkCommandBuffer h,VkCommandBufferResetFlags f){AVKCommandBuffer *c=(AVKCommandBuffer *)h;(void)f;if(!c||c->magic!=AVK_MAGIC_COMMAND)return VK_ERROR_INITIALIZATION_FAILED;c->commandCount=0;c->recording=c->executable=0;c->recordingError=VK_SUCCESS;return VK_SUCCESS;}
VKAPI_ATTR VkResult VKAPI_CALL vkBeginCommandBuffer(VkCommandBuffer h,const VkCommandBufferBeginInfo *bi){AVKCommandBuffer *c=(AVKCommandBuffer *)h;
 if(!c||c->magic!=AVK_MAGIC_COMMAND||!bi||bi->sType!=VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO||bi->pInheritanceInfo)return VK_ERROR_INITIALIZATION_FAILED;
 if(c->recording||(bi->flags&~VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT))return VK_ERROR_FEATURE_NOT_PRESENT;c->commandCount=0;c->recording=1;c->executable=0;c->recordingError=VK_SUCCESS;return VK_SUCCESS;}
static void record(VkCommandBuffer h,const AVKCommand *it){AVKCommandBuffer *c=(AVKCommandBuffer *)h;AVKCommand *p;uint32_t cap;
 if(!c||c->magic!=AVK_MAGIC_COMMAND||!c->recording||c->recordingError!=VK_SUCCESS)return;if(c->commandCount>=AVK_MAX_COMMANDS){c->recordingError=VK_ERROR_OUT_OF_HOST_MEMORY;return;}
 if(c->commandCount==c->commandCapacity){cap=c->commandCapacity?c->commandCapacity*2:32;p=realloc(c->commands,cap*sizeof(*p));if(!p){c->recordingError=VK_ERROR_OUT_OF_HOST_MEMORY;return;}c->commands=p;c->commandCapacity=cap;}c->commands[c->commandCount++]=*it;}
VKAPI_ATTR VkResult VKAPI_CALL vkEndCommandBuffer(VkCommandBuffer h){AVKCommandBuffer *c=(AVKCommandBuffer *)h;VkResult r;if(!c||c->magic!=AVK_MAGIC_COMMAND||!c->recording)return VK_ERROR_INITIALIZATION_FAILED;r=c->recordingError;c->recording=0;c->executable=r==VK_SUCCESS;return r;}
VKAPI_ATTR void VKAPI_CALL vkCmdBindAmigaSurfaceAMIGAVK(VkCommandBuffer h,VkSurfaceAMIGAVK s){AVKCommand it;memset(&it,0,sizeof(it));it.type=AVK_CMD_SURFACE;it.u.surface=AVK_OBJECT(s,AVKSurface);record(h,&it);}
VKAPI_ATTR void VKAPI_CALL vkCmdClearAmigaSurfaceAMIGAVK(VkCommandBuffer h,const VkClearColorValue *v){AVKCommand it;memset(&it,0,sizeof(it));it.type=AVK_CMD_CLEAR;if(v)it.u.clear=*v;record(h,&it);}
VKAPI_ATTR void VKAPI_CALL vkCmdBindPipeline(VkCommandBuffer h,VkPipelineBindPoint bp,VkPipeline p){AVKCommand it;memset(&it,0,sizeof(it));if(bp!=VK_PIPELINE_BIND_POINT_GRAPHICS)return;it.type=AVK_CMD_PIPELINE;it.u.pipeline=AVK_OBJECT(p,AVKPipeline);record(h,&it);}
VKAPI_ATTR void VKAPI_CALL vkCmdBindVertexBuffers(VkCommandBuffer h,uint32_t first,uint32_t n,const VkBuffer *b,const VkDeviceSize *o){AVKCommand it;if(first||n!=1||!b||!o)return;memset(&it,0,sizeof(it));it.type=AVK_CMD_VERTEX_BUFFER;it.u.vertex.buffer=AVK_OBJECT(b[0],AVKBuffer);it.u.vertex.offset=o[0];record(h,&it);}
VKAPI_ATTR void VKAPI_CALL vkCmdSetViewport(VkCommandBuffer h,uint32_t first,uint32_t n,const VkViewport *v){AVKCommand it;if(first||n!=1||!v)return;memset(&it,0,sizeof(it));it.type=AVK_CMD_VIEWPORT;it.u.viewport=v[0];record(h,&it);}
VKAPI_ATTR void VKAPI_CALL vkCmdSetScissor(VkCommandBuffer h,uint32_t first,uint32_t n,const VkRect2D *s){AVKCommand it;if(first||n!=1||!s)return;memset(&it,0,sizeof(it));it.type=AVK_CMD_SCISSOR;it.u.scissor=s[0];record(h,&it);}
VKAPI_ATTR void VKAPI_CALL vkCmdDraw(VkCommandBuffer h,uint32_t nv,uint32_t ni,uint32_t first,uint32_t fi){AVKCommand it;memset(&it,0,sizeof(it));it.type=AVK_CMD_DRAW;it.u.draw.vertices=nv;it.u.draw.instances=ni;it.u.draw.firstVertex=first;it.u.draw.firstInstance=fi;record(h,&it);}
static VkResult execute(AVKQueue *q,AVKCommandBuffer *c){
 AVKSurface *s=NULL;AVKPipeline *p=NULL;AVKBuffer *b=NULL;VkDeviceSize vo=0;VkViewport vp;VkRect2D sc;int haveV=0,haveS=0;uint32_t i;
 if(!c||c->magic!=AVK_MAGIC_COMMAND||!c->executable||c->recording||c->pool->device!=q->device)return VK_ERROR_INITIALIZATION_FAILED;memset(&vp,0,sizeof(vp));memset(&sc,0,sizeof(sc));
 for(i=0;i<c->commandCount;i++){const AVKCommand *it=&c->commands[i];switch(it->type){
 case AVK_CMD_SURFACE:s=it->u.surface;if(!s||s->magic!=AVK_MAGIC_SURFACE||s->instance!=q->device->instance)return VK_ERROR_SURFACE_LOST_KHR;haveV=haveS=0;break;
 case AVK_CMD_CLEAR:{uint32_t n,j,px;if(!s)return VK_ERROR_INITIALIZATION_FAILED;px=((uint32_t)avkClampByte(it->u.clear.float32[3])<<24)|((uint32_t)avkClampByte(it->u.clear.float32[0])<<16)|((uint32_t)avkClampByte(it->u.clear.float32[1])<<8)|avkClampByte(it->u.clear.float32[2]);n=s->width*s->height;for(j=0;j<n;j++)s->pixels[j]=px;break;}
 case AVK_CMD_PIPELINE:p=it->u.pipeline;if(!p||p->magic!=AVK_MAGIC_PIPELINE||p->device!=q->device)return VK_ERROR_INITIALIZATION_FAILED;break;
 case AVK_CMD_VERTEX_BUFFER:b=it->u.vertex.buffer;vo=it->u.vertex.offset;if(!b||b->magic!=AVK_MAGIC_BUFFER||!b->memory||b->device!=q->device)return VK_ERROR_INITIALIZATION_FAILED;break;
 case AVK_CMD_VIEWPORT:vp=it->u.viewport;haveV=1;break;case AVK_CMD_SCISSOR:sc=it->u.scissor;haveS=1;break;
 case AVK_CMD_DRAW:{uint32_t t;uint64_t first,last;const uint8_t *data;if(!s||!p||!b||!haveV||!haveS)return VK_ERROR_INITIALIZATION_FAILED;
 if(it->u.draw.instances!=1||it->u.draw.firstInstance||!it->u.draw.vertices||it->u.draw.vertices%3)return VK_ERROR_FEATURE_NOT_PRESENT;if(vo&3)return VK_ERROR_INITIALIZATION_FAILED;
 first=(uint64_t)b->memoryOffset+vo+(uint64_t)it->u.draw.firstVertex*24U;last=first+(uint64_t)it->u.draw.vertices*24U;
 if(last>(uint64_t)b->memoryOffset+b->size||last>b->memory->size)return VK_ERROR_INITIALIZATION_FAILED;data=b->memory->data+(uint32_t)first;
 for(t=0;t<it->u.draw.vertices/3;t++){float v[18];VkResult r;memcpy(v,data+t*72U,sizeof(v));r=avkRasterizeTriangle(s,p,v,&vp,&sc);if(r!=VK_SUCCESS)return r;}break;}
 }}return VK_SUCCESS;}
VKAPI_ATTR VkResult VKAPI_CALL vkQueueSubmit(VkQueue h,uint32_t n,const VkSubmitInfo *si,VkFence f){AVKQueue *q=(AVKQueue *)h;uint32_t i,j;VkResult r;
 if(!q||q->magic!=AVK_MAGIC_QUEUE)return VK_ERROR_DEVICE_LOST;if(f!=VK_NULL_HANDLE)return VK_ERROR_FEATURE_NOT_PRESENT;if(n&&!si)return VK_ERROR_INITIALIZATION_FAILED;
 for(i=0;i<n;i++){if(si[i].sType!=VK_STRUCTURE_TYPE_SUBMIT_INFO||si[i].waitSemaphoreCount||si[i].signalSemaphoreCount)return VK_ERROR_FEATURE_NOT_PRESENT;
 if(si[i].commandBufferCount&&!si[i].pCommandBuffers)return VK_ERROR_INITIALIZATION_FAILED;for(j=0;j<si[i].commandBufferCount;j++){r=execute(q,(AVKCommandBuffer *)si[i].pCommandBuffers[j]);if(r!=VK_SUCCESS)return r;}}return VK_SUCCESS;}
VKAPI_ATTR VkResult VKAPI_CALL vkCreateAmigaSurfaceAMIGAVK(VkInstance h,const VkAmigaSurfaceCreateInfoAMIGAVK *ci,const VkAllocationCallbacks *a,VkSurfaceAMIGAVK *out){
 AVKInstance *in=(AVKInstance *)h;AVKSurface *s;VkResult r;uint64_t bytes;if(!in||in->magic!=AVK_MAGIC_INSTANCE||!ci||!out||ci->sType!=VK_STRUCTURE_TYPE_AMIGA_SURFACE_CREATE_INFO_AMIGAVK)return VK_ERROR_INITIALIZATION_FAILED;if(noAlloc(a))return VK_ERROR_FEATURE_NOT_PRESENT;
 s=alloc0(sizeof(*s));if(!s)return VK_ERROR_OUT_OF_HOST_MEMORY;s->magic=AVK_MAGIC_SURFACE;s->instance=in;s->backend=ci->backend;s->width=ci->width;s->height=ci->height;
 r=avkPlatformCreateSurface(s,ci);if(r!=VK_SUCCESS){free(s);return r;}if(!s->width||!s->height||s->width>4096||s->height>4096){if(s->destroyPlatform)s->destroyPlatform(s);free(s);return VK_ERROR_INITIALIZATION_FAILED;}
 s->pitch=s->width*4U;bytes=(uint64_t)s->pitch*s->height;s->pixels=alloc0((size_t)bytes);if(!s->pixels){if(s->destroyPlatform)s->destroyPlatform(s);free(s);return VK_ERROR_OUT_OF_HOST_MEMORY;}*out=(VkSurfaceAMIGAVK)AVK_HANDLE(s);return VK_SUCCESS;}
VKAPI_ATTR void VKAPI_CALL vkDestroyAmigaSurfaceAMIGAVK(VkInstance h,VkSurfaceAMIGAVK x,const VkAllocationCallbacks *a){AVKSurface *s;(void)h;(void)a;if(x==VK_NULL_HANDLE)return;s=AVK_OBJECT(x,AVKSurface);if(s&&s->magic==AVK_MAGIC_SURFACE){s->magic=0;if(s->destroyPlatform)s->destroyPlatform(s);free(s->pixels);free(s);}}
VKAPI_ATTR VkResult VKAPI_CALL vkQueuePresentAmigaAMIGAVK(VkQueue h,VkSurfaceAMIGAVK x){AVKQueue *q=(AVKQueue *)h;AVKSurface *s=AVK_OBJECT(x,AVKSurface);
 if(!q||q->magic!=AVK_MAGIC_QUEUE||!s||s->magic!=AVK_MAGIC_SURFACE||s->instance!=q->device->instance||!s->present)return VK_ERROR_SURFACE_LOST_KHR;return s->present(s);}
VKAPI_ATTR VkBool32 VKAPI_CALL vkAmigaSurfaceShouldCloseAMIGAVK(VkSurfaceAMIGAVK x){AVKSurface *s=AVK_OBJECT(x,AVKSurface);if(!s||s->magic!=AVK_MAGIC_SURFACE)return VK_TRUE;return s->shouldClose?s->shouldClose(s):VK_FALSE;}
VKAPI_ATTR VkResult VKAPI_CALL vkGetAmigaSurfaceSizeAMIGAVK(VkSurfaceAMIGAVK x,uint32_t *w,uint32_t *h){AVKSurface *s=AVK_OBJECT(x,AVKSurface);if(!s||s->magic!=AVK_MAGIC_SURFACE||!w||!h)return VK_ERROR_SURFACE_LOST_KHR;*w=s->width;*h=s->height;return VK_SUCCESS;}
VKAPI_ATTR VkResult VKAPI_CALL vkReadAmigaSurfaceAMIGAVK(VkSurfaceAMIGAVK x,uint32_t *out,size_t n){AVKSurface *s=AVK_OBJECT(x,AVKSurface);size_t need;if(!s||s->magic!=AVK_MAGIC_SURFACE||!out)return VK_ERROR_SURFACE_LOST_KHR;need=(size_t)s->width*s->height;if(n<need)return VK_INCOMPLETE;memcpy(out,s->pixels,need*sizeof(uint32_t));return VK_SUCCESS;}
