#ifndef PE_IMAGES_H
#define PE_IMAGES_H


#include "numbers.h"
#include <stdbool.h>
#include <stdint.h>
#include <vulkan/vulkan_core.h>

typedef struct PImage{
  unsigned short int width;
  unsigned short int heigth;
  unsigned char* pixels_data;
}PImage;

typedef struct PTexture{
    unsigned int id;
		int format;
		bool gpu_loaded;
    VkImage image;
    VkDeviceMemory memory;
    u32 mip_level;
    VkSampler sampler;
    VkImageView image_view;
    int memory_file_descriptor;
    uint32_t width;
    uint32_t heigth;
}PTexture;

int pe_load_image(const char* path, PImage* image);
void free_image(PImage*);

int pe_load_texture(const char* path, PTexture*);
//a file that is not colour, see texture_load_from_memory_linear()
int pe_load_texture_linear(const char* path, PTexture*);

int pe_texture_white(PTexture*);

//light read from a Radiance .hdr: three floats a pixel, as bright as the file
//says
typedef struct PHdrImage {
    int width;
    int height;
    float* pixels;
}PHdrImage;

bool pe_load_hdr_image(const char* path, PHdrImage* image);
void pe_free_hdr_image(PHdrImage* image);

//keeps it as half precision light on the gpu, with mipmaps
void pe_texture_from_hdr_image(PTexture* texture, const PHdrImage* image);

bool pe_load_hdr_texture(const char* path, PTexture*);

int pe_texture_flat_normal(PTexture*);

int texture_load_from_memory_linear(PTexture* texture, u32 size, void* data);

int texture_load_from_memory(PTexture* texture,u32 size,void* data);

int image_load_from_memory(PImage* image,void* data, u32 size);

#endif
