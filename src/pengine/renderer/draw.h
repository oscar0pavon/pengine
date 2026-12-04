#ifndef PE_VK_DRAW_H
#define PE_VK_DRAW_H
#include "vulkan.h"
#include <pengine/model.h>

typedef struct PDrawModelCommand{
  PModel* model;
  VkPipelineLayout layout;
  VkCommandBuffer command_buffer;
  uint32_t image_index;

  //the environment a model of parts is lit by, bound as set 1
  VkDescriptorSet environment;

  //PShadowMap.set, for a layout of pe_vk_pipeline_layout_pbr_shadow
  VkDescriptorSet shadow;
} PDrawModelCommand;

void pe_vk_draw_simple_model(int i);
void pe_vk_draw_frame(PRenderTarget *target);
void pe_vk_draw_commands(PRenderTarget *target, VkCommandBuffer* cmd_buffer,
                         uint32_t index);
void pe_vk_draw_model(PDrawModelCommand* draw_model);

void pe_vk_draw_model_instanced(PDrawModelCommand *draw_model,
                                VkBuffer instance_buffer,
                                uint32_t instance_count);

#endif
