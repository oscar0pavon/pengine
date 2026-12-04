#ifndef PE_VK_SHADOW_H
#define PE_VK_SHADOW_H

#include <cglm/cglm.h>
#include <vulkan/vulkan_core.h>

#include "render_target.h"
#include "vk_buffer.h"
#include "pengine/model.h"

/* Real time shadows of one directional light. The casters are drawn into a
 * depth map from the light, and models drawn with pe_vk_pipeline_layout_pbr_shadow
 * and pbr_shadow_frag.spv look the map up, bound through
 * PDrawModelCommand.shadow. */
typedef struct PShadowMap {
  u32 size;

  VkImage image;
  VkDeviceMemory memory;
  VkImageView view;
  VkSampler sampler;

  VkRenderPass render_pass;
  VkFramebuffer framebuffer;
  VkPipeline pipeline;

  PBuffer buffer;
  VkDescriptorPool pool;

  //set 2 of pe_vk_pipeline_layout_pbr_shadow
  VkDescriptorSet set;

  //reads the depth as it is, for the ambient occlusion
  VkSampler depth_sampler;
  float occlusion_radius;

  mat4 light_view_projection;
} PShadowMap;

extern VkPipelineLayout pe_vk_pipeline_layout_pbr_shadow;

//the application's casters, recorded each frame before the main render pass
extern void (*pe_vk_draw_shadows)(PRenderTarget *target,
                                  VkCommandBuffer *cmd_buffer, uint32_t index);

//after pe_vk_init()
void pe_shadow_map_create(PShadowMap *shadow, u32 size);

//covers the sphere at centre. the matrix is shared with frames in flight, so
//call it before the first one
void pe_shadow_map_aim(PShadowMap *shadow, vec3 toward_light, vec3 centre,
                       float radius);

/* Screen space ambient occlusion of what is drawn with shadow->set. It reads
 * the depth seen by the camera, kept in a second map whose casters are the
 * whole scene. radius is how far, in world units, a surface hides another from
 * the light around it. Call before the first frame. */
void pe_shadow_map_occlude(PShadowMap *shadow, PShadowMap *camera_depth,
                           float radius);

//when the camera moves, and once after pe_shadow_map_occlude()
void pe_shadow_map_look(PShadowMap *shadow, PShadowMap *camera_depth,
                        mat4 view_projection);

//from pe_vk_draw_shadows: begin, one draw for each caster, end
void pe_shadow_map_begin(PShadowMap *shadow, VkCommandBuffer command);
void pe_shadow_map_draw(PShadowMap *shadow, VkCommandBuffer command,
                        PModel *model, mat4 model_matrix);
void pe_shadow_map_end(VkCommandBuffer command);

void pe_shadow_map_destroy(PShadowMap *shadow);

#endif
