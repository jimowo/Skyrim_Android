#include "rgds_display.h"
#include <xf86drm.h>
#include <xf86drmMode.h>
#include <drm_fourcc.h>
#include <sys/mman.h>
#include <sys/ioctl.h>
#include <poll.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <errno.h>
#include <time.h>
#include <pthread.h>
enum { W=640,H=480 };
#define CHECK(x) do {if(!(x)){fprintf(stderr,"check %s: %s\n",#x,strerror(errno));return 0;}}while(0)
#define VK(x) do {VkResult res=(x);if(res){fprintf(stderr,"%s: %d\n",#x,res);return 0;}}while(0)
typedef struct {
    VkBuffer buf;
    VkDeviceMemory mem;
    unsigned pitch,fb,handle;
    size_t size;
    char *map;
    int used;
    double render_ms;
} Slot;
static Slot slots[4];
static int interpolate,generated;
static VkDevice dev;
static VkCommandPool pool;
static VkCommandBuffer cmd;
static int fd=-1,offscreen,shown,checks,frames,flips;
static uint32_t id,crtc;
static drmModeCrtc *old;
static void *active;
static int failed;
static uint32_t last_width,last_height;
static VkFormat last_fmt;
static VkFilter filter;
static rgds_observer observe;
static VkFence ready;
static pthread_t worker;
static pthread_mutex_t gate=PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t changed=PTHREAD_COND_INITIALIZER;
static Slot *pending;
static int running,stopping,async_mode;
int rgds_async(void){return async_mode;}
void rgds_observe(rgds_observer cb){ observe=cb; }
#include "scale.h"

static int make_slot(Slot *s,uint32_t fourcc){
    struct drm_mode_create_dumb c={.width=W,.height=H,.bpp=32};
    CHECK(!ioctl(fd,DRM_IOCTL_MODE_CREATE_DUMB,&c));
    s->handle=c.handle; s->pitch=c.pitch; s->size=c.size;
    if(interpolate || observe || getenv("RGDS_CAPTURE_DIR")){
        struct drm_mode_map_dumb m={.handle=c.handle};
        CHECK(!ioctl(fd,DRM_IOCTL_MODE_MAP_DUMB,&m));
        s->map=mmap(NULL,c.size,PROT_READ|(interpolate?PROT_WRITE:0),MAP_SHARED,fd,m.offset);
        CHECK(s->map!=MAP_FAILED);
    }
    if(!offscreen){
        uint32_t hd[4]={c.handle},pitch[4]={c.pitch},off[4]={0};
        CHECK(!drmModeAddFB2(fd,W,H,fourcc,hd,pitch,off,&s->fb,0));
    }
    int dma;
    CHECK(!drmPrimeHandleToFD(fd,c.handle,DRM_CLOEXEC|DRM_RDWR,&dma));
    VkExternalMemoryBufferCreateInfo ex={VK_STRUCTURE_TYPE_EXTERNAL_MEMORY_BUFFER_CREATE_INFO,NULL,
        VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT};
    VkBufferCreateInfo bc={.sType=VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,.pNext=&ex,
        .size=c.size,.usage=VK_BUFFER_USAGE_TRANSFER_DST_BIT};
    VK(vkCreateBuffer(dev,&bc,NULL,&s->buf));
    VkMemoryRequirements req;
    vkGetBufferMemoryRequirements(dev,s->buf,&req);
    VkMemoryFdPropertiesKHR props={VK_STRUCTURE_TYPE_MEMORY_FD_PROPERTIES_KHR};
    PFN_vkGetMemoryFdPropertiesKHR get=(void*)vkGetDeviceProcAddr(dev,"vkGetMemoryFdPropertiesKHR");
    CHECK(get && c.size>=req.size);
    VK(get(dev,ex.handleTypes,dma,&props));
    unsigned bits=req.memoryTypeBits & props.memoryTypeBits;
    CHECK(bits);
    VkImportMemoryFdInfoKHR im={VK_STRUCTURE_TYPE_IMPORT_MEMORY_FD_INFO_KHR,NULL,ex.handleTypes,dma};
    VkMemoryAllocateInfo ai={VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,&im,c.size,__builtin_ctz(bits)};
    VK(vkAllocateMemory(dev,&ai,NULL,&s->mem));
    VK(vkBindBufferMemory(dev,s->buf,s->mem,0));
    return 1;
}
// Open before SDL or libmali can take the first DRM file description.
int rgds_open(void){
    if(fd>=0) return 1;
    offscreen=getenv("RGDS_OFFSCREEN")!=NULL;
    async_mode=!offscreen && !getenv("RGDS_SYNC");
    fd=open("/dev/dri/card0",O_RDWR|O_CLOEXEC);
    CHECK(fd>=0);
    if(!offscreen && !drmIsMaster(fd)) CHECK(!drmSetMaster(fd));
    printf("DRM master=%d offscreen=%d\n",drmIsMaster(fd),offscreen);
    return 1;
}
static int init(uint32_t family,VkFormat fmt){
    uint32_t fourcc=fmt==VK_FORMAT_B8G8R8A8_UNORM?DRM_FORMAT_XRGB8888:DRM_FORMAT_XBGR8888;
    CHECK(fmt==VK_FORMAT_B8G8R8A8_UNORM || fmt==VK_FORMAT_R8G8B8A8_UNORM);
    if(!offscreen){
        CHECK(drmIsMaster(fd));
        FILE *f=fopen("/sys/class/drm/card0-DSI-2/connector_id","r");
        CHECK(f && fscanf(f,"%u",&id)==1);
        fclose(f);
        drmModeConnector *con=drmModeGetConnector(fd,id);
        CHECK(con && con->connection==DRM_MODE_CONNECTED);
        drmModeEncoder *enc=drmModeGetEncoder(fd,con->encoder_id);
        CHECK(enc && enc->crtc_id);
        crtc=enc->crtc_id;
        old=drmModeGetCrtc(fd,crtc);
        CHECK(old && old->mode_valid && old->width==W && old->height==H);
        drmModeFreeEncoder(enc); drmModeFreeConnector(con);
    }
    const char *fg=getenv("RGDS_FG");
    interpolate=async_mode && !observe && fg && !strcmp(fg,"4");
    for(int i=0;i<(interpolate?4:2);i++) CHECK(make_slot(&slots[i],fourcc));
    if(!offscreen)printf("DSI-2 id=%u CRTC=%u FB=%u,%u\n",id,crtc,slots[0].fb,slots[1].fb);
    VkCommandPoolCreateInfo pc={VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,NULL,0,family};
    VK(vkCreateCommandPool(dev,&pc,NULL,&pool));
    VkCommandBufferAllocateInfo ca={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,.commandPool=pool,.commandBufferCount=1};
    VK(vkAllocateCommandBuffers(dev,&ca,&cmd));
    return 1;
}
static void flipped(int file,unsigned seq,unsigned sec,unsigned usec,void *data){
    *(int*)data=1;
}
static int display(Slot *s){
    if(!shown){
        CHECK(!drmModeSetCrtc(fd,crtc,s->fb,0,0,&id,1,&old->mode));
        shown=1;
    } else {
        int done=0;
        CHECK(!drmModePageFlip(fd,crtc,s->fb,DRM_MODE_PAGE_FLIP_EVENT,&done));
        drmEventContext ctx={.version=2,.page_flip_handler=flipped};
        struct pollfd pfd={fd,POLLIN,0};
        while(!done){
            int n=poll(&pfd,1,1500);
            if(n<0 && errno==EINTR)continue;
            CHECK(n>0 && (pfd.revents&POLLIN) && !drmHandleEvent(fd,&ctx));
        }
        flips++;
    }
    if(frames<3 || frames%30==0){
        drmModeCrtc *now=drmModeGetCrtc(fd,crtc);
        CHECK(now && now->mode_valid && now->buffer_id==s->fb);
        drmModeFreeCrtc(now);
        checks++;
    }
    return 1;
}
#include "interpolate.h"
static int present_slot(Slot *s);

// A single outstanding copy owns the pool and the next scanout buffer.
// Wait for both its Vulkan fence and DRM flip before either can be reused.
static void *present_worker(void *arg){
    pthread_mutex_lock(&gate);
    while(!stopping){
        while(!pending && !stopping) pthread_cond_wait(&changed,&gate);
        if(stopping) break;
        Slot *s=pending;
        pthread_mutex_unlock(&gate);
        if(vkWaitForFences(dev,1,&ready,VK_TRUE,UINT64_MAX)==VK_SUCCESS)
            present_slot(s);
        else fprintf(stderr,"RGDS: copy fence wait failed\n");
        pthread_mutex_lock(&gate);
        pending=NULL;
        pthread_cond_broadcast(&changed);
    }
    pthread_mutex_unlock(&gate);
    return NULL;
}
int rgds_drain(void *owner){
    if(!running || active!=owner) return 1;
    pthread_mutex_lock(&gate);
    while(pending) pthread_cond_wait(&changed,&gate);
    pthread_mutex_unlock(&gate);
    return !failed;
}
int rgds_frame(void *owner,VkPhysicalDevice gpu,VkDevice device,VkQueue q,uint32_t family,
               VkImage image,VkImageLayout layout,VkFormat fmt,uint32_t width,uint32_t height,double render_ms){
    CHECK(fd>=0 && !failed && width && height);
    if(!dev){
        dev=device; active=owner;
        failed=1;
        CHECK(init(family,VK_FORMAT_B8G8R8A8_UNORM));
        if(async_mode && !observe){
            VkFenceCreateInfo ci={.sType=VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
            VK(vkCreateFence(dev,&ci,NULL,&ready));
            CHECK(!pthread_create(&worker,NULL,present_worker,NULL));
            running=1;
        }
        failed=0;
    }
    CHECK(dev==device && active==owner);
    failed=1;
    int convert=width!=W || height!=H || fmt!=VK_FORMAT_B8G8R8A8_UNORM;
    if(width!=last_width || height!=last_height || fmt!=last_fmt){
        printf("DXVK %ux%u fmt=%d -> 640x480 %s\n",width,height,fmt,convert?"blit":"copy");
        if(convert){
            VkFormatProperties src,dst;
            vkGetPhysicalDeviceFormatProperties(gpu,fmt,&src);
            vkGetPhysicalDeviceFormatProperties(gpu,VK_FORMAT_B8G8R8A8_UNORM,&dst);
            CHECK(src.optimalTilingFeatures & VK_FORMAT_FEATURE_BLIT_SRC_BIT);
            CHECK(dst.optimalTilingFeatures & VK_FORMAT_FEATURE_BLIT_DST_BIT);
            filter=src.optimalTilingFeatures & VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT ?
                VK_FILTER_LINEAR:VK_FILTER_NEAREST;
            CHECK(prepare_scale(gpu));
        }
        last_width=width; last_height=height; last_fmt=fmt;
    }
    Slot *s=&slots[frames%2];
    s->render_ms=render_ms;
    VK(vkResetCommandPool(dev,pool,0));
    VkCommandBufferBeginInfo begin={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
        .flags=VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
    VK(vkBeginCommandBuffer(cmd,&begin));
    VkImageMemoryBarrier img={.sType=VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
        .srcAccessMask=VK_ACCESS_MEMORY_WRITE_BIT,.dstAccessMask=VK_ACCESS_TRANSFER_READ_BIT,
        .oldLayout=layout,.newLayout=VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
        .srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,
        .image=image,.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1}};
    VkBufferMemoryBarrier buf={.sType=VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER,
        .dstAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT,.srcQueueFamilyIndex=VK_QUEUE_FAMILY_EXTERNAL,
        .dstQueueFamilyIndex=family,.buffer=s->buf,.size=VK_WHOLE_SIZE};
    vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,
        0,0,NULL,s->used,&buf,1,&img);
    VkBufferImageCopy copy={.bufferRowLength=s->pitch/4,.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},.imageExtent={W,H,1}};
    if(convert) record_scale(image,width,height,filter);
    vkCmdCopyImageToBuffer(cmd,convert?scaled:image,img.newLayout,s->buf,1,&copy);
    img.oldLayout=img.newLayout; img.newLayout=layout;
    img.srcAccessMask=VK_ACCESS_TRANSFER_READ_BIT;
    img.dstAccessMask=VK_ACCESS_MEMORY_READ_BIT|VK_ACCESS_MEMORY_WRITE_BIT;
    buf.srcQueueFamilyIndex=family; buf.dstQueueFamilyIndex=VK_QUEUE_FAMILY_EXTERNAL;
    buf.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT; buf.dstAccessMask=0;
    vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,
        0,0,NULL,1,&buf,1,&img);
    VK(vkEndCommandBuffer(cmd));
    VkSubmitInfo submit={.sType=VK_STRUCTURE_TYPE_SUBMIT_INFO,.commandBufferCount=1,.pCommandBuffers=&cmd};
    if(running) VK(vkResetFences(dev,1,&ready));
    VK(vkQueueSubmit(q,1,&submit,ready));
    s->used=1;
    if(running){
        pthread_mutex_lock(&gate);
        pending=s;
        pthread_cond_signal(&changed);
        pthread_mutex_unlock(&gate);
        return 1;
    }
    VK(vkQueueWaitIdle(q));
    return present_slot(s);
}
static int present_slot(Slot *s){
    if(interpolate) CHECK(intermediate(s));
    const char *capture=getenv("RGDS_CAPTURE_DIR");
    if(s->map && frames%30==0 && capture){
        char tmp[256],path[256];
        CHECK(snprintf(tmp,sizeof(tmp),"%s/frame.tmp",capture)<(int)sizeof(tmp));
        CHECK(snprintf(path,sizeof(path),"%s/frame.bgra",capture)<(int)sizeof(path));
        FILE *f=fopen(tmp,"wb");
        if(f){
            int y=0;
            for(;y<H;y++) if(fwrite(s->map+y*s->pitch,4,W,f)!=W) break;
            if(!fclose(f) && y==H) rename(tmp,path);
        }
    }
    if(observe) CHECK(observe(s->map,s->pitch,frames));
    if(!offscreen) CHECK(display(s));
    if(!offscreen){
        static double start,last,worst;
        static int first,first_flip;
        struct timespec ts;
        clock_gettime(CLOCK_MONOTONIC,&ts);
        double now=ts.tv_sec+ts.tv_nsec*1e-9;
        if(!frames){start=last=now; first=first_flip=0; worst=0;}
        if(now-last>worst) worst=now-last;
        last=now;
        if(now-start>=5){
            fprintf(stderr,"DSI-2 %.2f fps over %.2fs, max interval %.1f ms, flips=%d checks=%d\n",
                (frames-first)/(now-start),now-start,worst*1000,flips,checks);
            if(interpolate) fprintf(stderr,"FG native=%d total=%d output=%.2f fps generated=%d\n",
                frames-first,flips-first_flip,(flips-first_flip)/(now-start),generated);
            start=now; first=frames; first_flip=flips; worst=0;
        }
    }
    frames++; failed=0;
    return 1;
}
int rgds_finish(void){
    if(running){
        rgds_drain(active);
        pthread_mutex_lock(&gate);
        stopping=1;
        pthread_cond_signal(&changed);
        pthread_mutex_unlock(&gate);
        pthread_join(worker,NULL);
        running=stopping=0;
    }
    printf("presented=%d flips=%d CRTC checks=%d\n",frames,flips,checks);
    if(!dev)return 0;
    int ok=!failed && frames>0 && (offscreen || (checks && flips==frames-1+generated));
    vkDeviceWaitIdle(dev);
    vkDestroyFence(dev,ready,NULL);
    ready=VK_NULL_HANDLE;
    if(old && old->buffer_id && drmModeSetCrtc(fd,crtc,old->buffer_id,old->x,old->y,&id,1,&old->mode))
        perror("restore CRTC");
    if(old) drmModeFreeCrtc(old);
    vkDestroyCommandPool(dev,pool,NULL);
    vkDestroyImage(dev,scaled,NULL);
    vkFreeMemory(dev,scale_mem,NULL);
    for(int i=0;i<(interpolate?4:2);i++){
        Slot *s=&slots[i];
        if(s->fb)drmModeRmFB(fd,s->fb);
        vkDestroyBuffer(dev,s->buf,NULL);
        vkFreeMemory(dev,s->mem,NULL);
        if(s->map && s->map!=MAP_FAILED)munmap(s->map,s->size);
        if(s->handle){
            struct drm_mode_destroy_dumb d={.handle=s->handle};
            ioctl(fd,DRM_IOCTL_MODE_DESTROY_DUMB,&d);
        }
    }
    memset(slots,0,sizeof(slots));
    active=NULL; dev=NULL; old=NULL; pool=VK_NULL_HANDLE; scaled=VK_NULL_HANDLE; scale_mem=VK_NULL_HANDLE;
    shown=checks=frames=flips=failed=0;
    interpolate=generated=0;
    last_width=last_height=0;
    return ok;
}
void rgds_detach(void *owner){
    if(active==owner) rgds_finish();
}
