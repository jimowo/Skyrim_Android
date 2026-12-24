#pragma once
#include <vulkan/vulkan_core.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef int (*rgds_observer)(const char *pixels, unsigned pitch, unsigned frame);
void rgds_observe(rgds_observer cb);
int rgds_open(void);
int rgds_drain(void *owner);
int rgds_async(void);
int rgds_frame(void *owner, VkPhysicalDevice gpu, VkDevice dev, VkQueue queue,
    uint32_t family, VkImage image, VkImageLayout layout, VkFormat fmt, uint32_t width, uint32_t height,
    double render_ms);
void rgds_detach(void *owner);
int rgds_finish(void);
#ifdef __cplusplus
}
#endif
