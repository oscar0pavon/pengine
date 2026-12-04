#include "shadow.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

#include <cglm/clipspace/ortho_rh_zo.h>
#include <cglm/clipspace/view_rh_zo.h>

#include <pengine/file_loader.h>
#include <pengine/files.h>
#include <pengine/macros.h>
#include <pengine/vertex.h>

#include "descriptor_set.h"
#include "pipeline.h"
#include "shader_module.h"
#include "vulkan.h"

#define PE_SHADOW_FORMAT VK_FORMAT_D32_SFLOAT

VkPipelineLayout pe_vk_pipeline_layout_pbr_shadow;

void (*pe_vk_draw_shadows)(PRenderTarget *target, VkCommandBuffer *cmd_buffer,
                           uint32_t index) = NULL;

//set 2 as the shaders see it
typedef struct ShadowBlock {
  mat4 light_view_projection;
  mat4 view_projection;
  mat4 inverse_view_projection;
  //x: the radius of the ambient occlusion, 0 for none
  vec4 occlusion;
} ShadowBlock;

static VkDescriptorSetLayout set_layout;
static VkPipelineLayout caster_layout;

static void create_layouts(void) {
  VkDescriptorSetLayoutBinding bindings[3] = {
      {0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, VK_SHADER_STAGE_FRAGMENT_BIT},
      {1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1,
       VK_SHADER_STAGE_FRAGMENT_BIT},
      {2, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1,
       VK_SHADER_STAGE_FRAGMENT_BIT}};
  VkDescriptorSetLayoutCreateInfo set_info = {
      .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
      .bindingCount = 3,
      .pBindings = bindings};
  VKVALID(vkCreateDescriptorSetLayout(vk_device, &set_info, NULL, &set_layout),
          "Can't create shadow descriptor set layout");

  VkDescriptorSetLayout sets[] = {pe_vk_descriptor_set_layout_material,
                                  pe_vk_descriptor_set_layout_environment,
                                  set_layout};
  VkPushConstantRange material = {VK_SHADER_STAGE_FRAGMENT_BIT, 0,
                                  sizeof(PPartMaterial)};
  VkPipelineLayoutCreateInfo info = {
      .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
      .setLayoutCount = 3,
      .pSetLayouts = sets,
      .pushConstantRangeCount = 1,
      .pPushConstantRanges = &material};
  VKVALID(vkCreatePipelineLayout(vk_device, &info, NULL,
                                 &pe_vk_pipeline_layout_pbr_shadow),
          "Can't create pbr shadow pipeline layout");

  VkPushConstantRange matrix = {VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(mat4)};
  VkPipelineLayoutCreateInfo caster = {
      .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
      .pushConstantRangeCount = 1,
      .pPushConstantRanges = &matrix};
  VKVALID(vkCreatePipelineLayout(vk_device, &caster, NULL, &caster_layout),
          "Can't create shadow pipeline layout");
}

static u32 device_local_memory_type(u32 allowed) {
  VkPhysicalDeviceMemoryProperties properties;
  vkGetPhysicalDeviceMemoryProperties(vk_physical_device, &properties);
  for (u32 i = 0; i < properties.memoryTypeCount; i++)
    if ((allowed & (1u << i)) && (properties.memoryTypes[i].propertyFlags &
                                  VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT))
      return i;
  return 0;
}

static void create_image(PShadowMap *shadow) {
  VkImageCreateInfo info = {
      .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
      .imageType = VK_IMAGE_TYPE_2D,
      .format = PE_SHADOW_FORMAT,
      .extent = {shadow->size, shadow->size, 1},
      .mipLevels = 1,
      .arrayLayers = 1,
      .samples = VK_SAMPLE_COUNT_1_BIT,
      .usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT |
               VK_IMAGE_USAGE_SAMPLED_BIT};
  VKVALID(vkCreateImage(vk_device, &info, NULL, &shadow->image),
          "Can't create shadow image");

  VkMemoryRequirements requirements;
  vkGetImageMemoryRequirements(vk_device, shadow->image, &requirements);
  VkMemoryAllocateInfo allocation = {
      .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
      .allocationSize = requirements.size,
      .memoryTypeIndex = device_local_memory_type(requirements.memoryTypeBits)};
  VKVALID(vkAllocateMemory(vk_device, &allocation, NULL, &shadow->memory),
          "Can't allocate shadow memory");
  vkBindImageMemory(vk_device, shadow->image, shadow->memory, 0);

  VkImageViewCreateInfo view = {
      .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
      .image = shadow->image,
      .viewType = VK_IMAGE_VIEW_TYPE_2D,
      .format = PE_SHADOW_FORMAT,
      .subresourceRange = {VK_IMAGE_ASPECT_DEPTH_BIT, 0, 1, 0, 1}};
  VKVALID(vkCreateImageView(vk_device, &view, NULL, &shadow->view),
          "Can't create shadow image view");

  //outside the map is lit: the border is the farthest depth
  VkSamplerCreateInfo sampler = {
      .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
      .magFilter = VK_FILTER_LINEAR,
      .minFilter = VK_FILTER_LINEAR,
      .addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER,
      .addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER,
      .addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER,
      .borderColor = VK_BORDER_COLOR_FLOAT_OPAQUE_WHITE,
      .compareEnable = VK_TRUE,
      .compareOp = VK_COMPARE_OP_LESS_OR_EQUAL};
  VKVALID(vkCreateSampler(vk_device, &sampler, NULL, &shadow->sampler),
          "Can't create shadow sampler");

  sampler.magFilter = sampler.minFilter = VK_FILTER_NEAREST;
  sampler.compareEnable = VK_FALSE;
  VKVALID(vkCreateSampler(vk_device, &sampler, NULL, &shadow->depth_sampler),
          "Can't create depth sampler");
}

//the dependencies order the writes of this frame against the reads of the one
//before it, since there is one map for all of them
static void create_render_pass(PShadowMap *shadow) {
  VkAttachmentDescription depth = {
      .format = PE_SHADOW_FORMAT,
      .samples = VK_SAMPLE_COUNT_1_BIT,
      .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
      .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
      .stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
      .stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
      .finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL};
  VkAttachmentReference reference = {
      0, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};
  VkSubpassDescription subpass = {
      .pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS,
      .pDepthStencilAttachment = &reference};
  VkSubpassDependency dependencies[2] = {
      {.srcSubpass = VK_SUBPASS_EXTERNAL,
       .dstSubpass = 0,
       .srcStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
       .dstStageMask = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT,
       .srcAccessMask = VK_ACCESS_SHADER_READ_BIT,
       .dstAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT},
      {.srcSubpass = 0,
       .dstSubpass = VK_SUBPASS_EXTERNAL,
       .srcStageMask = VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT,
       .dstStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
       .srcAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
       .dstAccessMask = VK_ACCESS_SHADER_READ_BIT}};
  VkRenderPassCreateInfo info = {
      .sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO,
      .attachmentCount = 1,
      .pAttachments = &depth,
      .subpassCount = 1,
      .pSubpasses = &subpass,
      .dependencyCount = 2,
      .pDependencies = dependencies};
  VKVALID(vkCreateRenderPass(vk_device, &info, NULL, &shadow->render_pass),
          "Can't create shadow render pass");

  VkFramebufferCreateInfo framebuffer = {
      .sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,
      .renderPass = shadow->render_pass,
      .attachmentCount = 1,
      .pAttachments = &shadow->view,
      .width = shadow->size,
      .height = shadow->size,
      .layers = 1};
  VKVALID(vkCreateFramebuffer(vk_device, &framebuffer, NULL,
                              &shadow->framebuffer),
          "Can't create shadow framebuffer");
}

static void create_pipeline(PShadowMap *shadow) {
  File code;
  ZERO(code);
  pe_file_openb(file_shadow_vert_spv, &code);
  VkShaderModule module = pe_vk_shader_module_create(&code);

  VkPipelineShaderStageCreateInfo stage = {
      .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
      .stage = VK_SHADER_STAGE_VERTEX_BIT,
      .module = module,
      .pName = "main"};
  VkVertexInputBindingDescription binding = {0, sizeof(PVertex),
                                             VK_VERTEX_INPUT_RATE_VERTEX};
  VkVertexInputAttributeDescription position = {
      0, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(PVertex, position)};
  VkPipelineVertexInputStateCreateInfo vertex_input = {
      .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
      .vertexBindingDescriptionCount = 1,
      .pVertexBindingDescriptions = &binding,
      .vertexAttributeDescriptionCount = 1,
      .pVertexAttributeDescriptions = &position};
  VkPipelineInputAssemblyStateCreateInfo assembly =
      pe_vk_pipeline_get_default_input_assembly();
  VkViewport viewport = {0, 0, shadow->size, shadow->size, 0, 1};
  VkRect2D scissor = {{0, 0}, {shadow->size, shadow->size}};
  VkPipelineViewportStateCreateInfo viewport_state = {
      .sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
      .viewportCount = 1,
      .pViewports = &viewport,
      .scissorCount = 1,
      .pScissors = &scissor};
  //the slope scaled bias keeps a surface from shadowing itself
  VkPipelineRasterizationStateCreateInfo rasterization =
      pe_vk_pipeline_get_default_rasterization();
  rasterization.depthBiasEnable = VK_TRUE;
  rasterization.depthBiasConstantFactor = 1.25f;
  rasterization.depthBiasSlopeFactor = 1.75f;
  VkPipelineMultisampleStateCreateInfo multisample = {
      .sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
      .rasterizationSamples = VK_SAMPLE_COUNT_1_BIT};
  VkPipelineDepthStencilStateCreateInfo depth =
      pe_vk_pipeline_get_default_depth_stencil();

  VkGraphicsPipelineCreateInfo info = {
      .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
      .stageCount = 1,
      .pStages = &stage,
      .pVertexInputState = &vertex_input,
      .pInputAssemblyState = &assembly,
      .pViewportState = &viewport_state,
      .pRasterizationState = &rasterization,
      .pMultisampleState = &multisample,
      .pDepthStencilState = &depth,
      .layout = caster_layout,
      .renderPass = shadow->render_pass};
  VKVALID(vkCreateGraphicsPipelines(vk_device, VK_NULL_HANDLE, 1, &info, NULL,
                                    &shadow->pipeline),
          "Can't create shadow pipeline");
  vkDestroyShaderModule(vk_device, module, NULL);
}

static void write_depth(PShadowMap *shadow, PShadowMap *camera_depth) {
  VkDescriptorImageInfo image = {
      camera_depth->depth_sampler, camera_depth->view,
      VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL};
  VkWriteDescriptorSet write = {
      .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
      .dstSet = shadow->set,
      .dstBinding = 2,
      .descriptorCount = 1,
      .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
      .pImageInfo = &image};
  vkUpdateDescriptorSets(vk_device, 1, &write, 0, NULL);
}

static void upload(PShadowMap *shadow, size_t offset, const void *data,
                   size_t size) {
  void *mapped;
  vkMapMemory(vk_device, shadow->buffer.memory, offset, size, 0, &mapped);
  memcpy(mapped, data, size);
  vkUnmapMemory(vk_device, shadow->buffer.memory);
}

static void create_set(PShadowMap *shadow) {
  VkDescriptorPoolSize sizes[2] = {
      {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1},
      {VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 2}};
  VkDescriptorPoolCreateInfo pool = {
      .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
      .maxSets = 1,
      .poolSizeCount = 2,
      .pPoolSizes = sizes};
  VKVALID(vkCreateDescriptorPool(vk_device, &pool, NULL, &shadow->pool),
          "Can't create shadow descriptor pool");
  VkDescriptorSetAllocateInfo allocation = {
      .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
      .descriptorPool = shadow->pool,
      .descriptorSetCount = 1,
      .pSetLayouts = &set_layout};
  VKVALID(vkAllocateDescriptorSets(vk_device, &allocation, &shadow->set),
          "Can't allocate shadow descriptor set");

  VkDescriptorBufferInfo buffer = {shadow->buffer.buffer, 0,
                                   sizeof(ShadowBlock)};
  VkDescriptorImageInfo image = {
      shadow->sampler, shadow->view,
      VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL};
  VkWriteDescriptorSet writes[2] = {
      {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
       .dstSet = shadow->set,
       .dstBinding = 0,
       .descriptorCount = 1,
       .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
       .pBufferInfo = &buffer},
      {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
       .dstSet = shadow->set,
       .dstBinding = 1,
       .descriptorCount = 1,
       .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
       .pImageInfo = &image}};
  vkUpdateDescriptorSets(vk_device, 2, writes, 0, NULL);
  //unread until there is an occlusion, but it has to be valid
  write_depth(shadow, shadow);
}

void pe_shadow_map_create(PShadowMap *shadow, u32 size) {
  ZERO(*shadow);
  shadow->size = size;
  glm_mat4_identity(shadow->light_view_projection);

  if (pe_vk_pipeline_layout_pbr_shadow == VK_NULL_HANDLE)
    create_layouts();

  create_image(shadow);
  create_render_pass(shadow);
  create_pipeline(shadow);
  ShadowBlock block;
  ZERO(block);
  glm_mat4_identity(block.light_view_projection);
  shadow->buffer = pe_vk_create_buffer(sizeof(block), &block,
                                       VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);
  create_set(shadow);
}

void pe_shadow_map_aim(PShadowMap *shadow, vec3 toward_light, vec3 centre,
                       float radius) {
  vec3 direction, eye;
  glm_vec3_normalize_to(toward_light, direction);
  glm_vec3_scale(direction, radius * 2, eye);
  glm_vec3_add(eye, centre, eye);

  vec3 up = {0, 0, 1};
  if (fabsf(direction[2]) > 0.99f)
    glm_vec3_copy((vec3){0, 1, 0}, up);

  mat4 view, projection;
  glm_lookat_rh_zo(eye, centre, up, view);
  glm_ortho_rh_zo(-radius, radius, -radius, radius, 0, radius * 4, projection);
  glm_mat4_mul(projection, view, shadow->light_view_projection);

  upload(shadow, 0, shadow->light_view_projection, sizeof(mat4));
}

void pe_shadow_map_occlude(PShadowMap *shadow, PShadowMap *camera_depth,
                           float radius) {
  shadow->occlusion_radius = radius;
  write_depth(shadow, camera_depth);
}

void pe_shadow_map_look(PShadowMap *shadow, PShadowMap *camera_depth,
                        mat4 view_projection) {
  glm_mat4_copy(view_projection, camera_depth->light_view_projection);

  ShadowBlock block;
  ZERO(block);
  glm_mat4_copy(view_projection, block.view_projection);
  glm_mat4_inv(view_projection, block.inverse_view_projection);
  block.occlusion[0] = shadow->occlusion_radius;
  upload(shadow, offsetof(ShadowBlock, view_projection), block.view_projection,
         sizeof(block) - offsetof(ShadowBlock, view_projection));
}

void pe_shadow_map_begin(PShadowMap *shadow, VkCommandBuffer command) {
  VkClearValue farthest = {.depthStencil = {1, 0}};
  VkRenderPassBeginInfo info = {
      .sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
      .renderPass = shadow->render_pass,
      .framebuffer = shadow->framebuffer,
      .renderArea.extent = {shadow->size, shadow->size},
      .clearValueCount = 1,
      .pClearValues = &farthest};
  vkCmdBeginRenderPass(command, &info, VK_SUBPASS_CONTENTS_INLINE);
  vkCmdBindPipeline(command, VK_PIPELINE_BIND_POINT_GRAPHICS,
                    shadow->pipeline);
}

void pe_shadow_map_draw(PShadowMap *shadow, VkCommandBuffer command,
                        PModel *model, mat4 model_matrix) {
  mat4 light_model;
  glm_mat4_mul(shadow->light_view_projection, model_matrix, light_model);
  vkCmdPushConstants(command, caster_layout, VK_SHADER_STAGE_VERTEX_BIT, 0,
                     sizeof(mat4), light_model);

  VkDeviceSize offset = 0;
  vkCmdBindVertexBuffers(command, 0, 1, &model->vertex_buffer.buffer, &offset);
  vkCmdBindIndexBuffer(command, model->index_buffer.buffer, 0,
                       model->index_array.element_bytes_size == 4
                           ? VK_INDEX_TYPE_UINT32
                           : VK_INDEX_TYPE_UINT16);
  vkCmdDrawIndexed(command, model->index_array.count, 1, 0, 0, 0);
}

void pe_shadow_map_end(VkCommandBuffer command) { vkCmdEndRenderPass(command); }

void pe_shadow_map_destroy(PShadowMap *shadow) {
  vkDeviceWaitIdle(vk_device);
  vkDestroyDescriptorPool(vk_device, shadow->pool, NULL);
  vkDestroyBuffer(vk_device, shadow->buffer.buffer, NULL);
  vkFreeMemory(vk_device, shadow->buffer.memory, NULL);
  vkDestroyPipeline(vk_device, shadow->pipeline, NULL);
  vkDestroyFramebuffer(vk_device, shadow->framebuffer, NULL);
  vkDestroyRenderPass(vk_device, shadow->render_pass, NULL);
  vkDestroySampler(vk_device, shadow->sampler, NULL);
  vkDestroySampler(vk_device, shadow->depth_sampler, NULL);
  vkDestroyImageView(vk_device, shadow->view, NULL);
  vkDestroyImage(vk_device, shadow->image, NULL);
  vkFreeMemory(vk_device, shadow->memory, NULL);
  ZERO(*shadow);
}
