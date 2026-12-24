// Optional GPU conversion to a fixed 640x480 BGRX scanout. No CPU readback.
static VkImage scaled;
static VkDeviceMemory scale_mem;
static int prepare_scale(VkPhysicalDevice gpu){
    if(scaled) return 1;
    VkImageCreateInfo ci={.sType=VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
        .imageType=VK_IMAGE_TYPE_2D,.format=VK_FORMAT_B8G8R8A8_UNORM,
        .extent={W,H,1},.mipLevels=1,.arrayLayers=1,.samples=1,
        .usage=VK_IMAGE_USAGE_TRANSFER_SRC_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT};
    VK(vkCreateImage(dev,&ci,NULL,&scaled));
    VkMemoryRequirements req;
    vkGetImageMemoryRequirements(dev,scaled,&req);
    VkPhysicalDeviceMemoryProperties props;
    vkGetPhysicalDeviceMemoryProperties(gpu,&props);
    uint32_t bits=req.memoryTypeBits;
    for(uint32_t i=0;i<props.memoryTypeCount;i++){
        if((bits&(1u<<i)) && (props.memoryTypes[i].propertyFlags&VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT)){
            bits=1u<<i; break;
        }
    }
    CHECK(bits);
    VkMemoryAllocateInfo ai={VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,NULL,req.size,__builtin_ctz(bits)};
    VK(vkAllocateMemory(dev,&ai,NULL,&scale_mem));
    VK(vkBindImageMemory(dev,scaled,scale_mem,0));
    return 1;
}
static void record_scale(VkImage src,int width,int height,VkFilter filter){
    int w=W,h=H;
    if(width*H>height*W) h=height*W/width;
    else w=width*H/height;
    int x=(W-w)/2,y=(H-h)/2;
    VkImageMemoryBarrier b={.sType=VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
        .dstAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT,.oldLayout=VK_IMAGE_LAYOUT_UNDEFINED,
        .newLayout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,.srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,
        .dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.image=scaled,
        .subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1}};
    vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,0,NULL,0,NULL,1,&b);
    if(w<W || h<H){
        VkClearColorValue black={{0,0,0,1}};
        vkCmdClearColorImage(cmd,scaled,b.newLayout,&black,1,&b.subresourceRange);
        b.oldLayout=b.newLayout;
        b.srcAccessMask=b.dstAccessMask;
        vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,0,NULL,0,NULL,1,&b);
    }
    VkImageBlit blit={.srcSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},
        .srcOffsets={{0,0,0},{width,height,1}},.dstSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},
        .dstOffsets={{x,y,0},{x+w,y+h,1}}};
    vkCmdBlitImage(cmd,src,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,scaled,b.newLayout,1,&blit,filter);
    b.oldLayout=b.newLayout; b.newLayout=VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    b.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT; b.dstAccessMask=VK_ACCESS_TRANSFER_READ_BIT;
    vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,0,NULL,0,NULL,1,&b);
}
