#!/bin/sh

WORKDIR=$(pwd)

FILE=${WORKDIR}/src/pengine/files.h
touch ${FILE}


echo "#ifndef _FILES_H_" > ${FILE}
echo "#define _FILES_H_" >> ${FILE}


#editor gizmos, for the out of tree editor rather than the library itself
echo "#define file_translate_glb \"${WORKDIR}/content/editor/translate.glb\"" >> ${FILE}
echo "#define file_rotate_glb \"${WORKDIR}/content/editor/rotate.glb\"" >> ${FILE}
echo "#define file_scale_glb \"${WORKDIR}/content/editor/scale.glb\"" >> ${FILE}
echo "#define file_camera_gltf \"${WORKDIR}/content/editor/camera.gltf\"" >> ${FILE}
echo "#define file_player_start_glb \"${WORKDIR}/content/editor/player_start.gltf\"" >> ${FILE}


echo "#define file_transform_jpg \"${WORKDIR}/content/editor/transform_gizmo.jpg\"" >> ${FILE}
echo "#define file_rotate_png \"${WORKDIR}/content/editor/rotate_gizmo.png\"" >> ${FILE}
echo "#define file_camera_jpg \"${WORKDIR}/content/editor/camera_gizmo.jpg\"" >> ${FILE}
echo "#define file_player_start_jpg \"${WORKDIR}/content/editor/player_start_gizmo.jpg\"" >> ${FILE}


#vulkan shader .spv


echo "#define file_other_vert_spv \"${WORKDIR}/src/shaders/other_vert.spv\"" >> ${FILE}
echo "#define file_blue_frag_spv \"${WORKDIR}/src/shaders/blue_frag.spv\"" >> ${FILE}
echo "#define file_vert_spv \"${WORKDIR}/src/shaders/vert.spv\"" >> ${FILE}
echo "#define file_frag_spv \"${WORKDIR}/src/shaders/frag.spv\"" >> ${FILE}
echo "#define file_in_position_spv \"${WORKDIR}/src/shaders/in_position_vert.spv\"" >> ${FILE}
echo "#define file_diffuse_vert_spv \"${WORKDIR}/src/shaders/diffuse_vert.spv\"" >> ${FILE}
echo "#define file_diffuse_frag_spv \"${WORKDIR}/src/shaders/diffuse_frag.spv\"" >> ${FILE}
echo "#define file_diffuse_cutout_frag_spv \"${WORKDIR}/src/shaders/diffuse_cutout_frag.spv\"" >> ${FILE}
echo "#define file_color_vert_spv \"${WORKDIR}/src/shaders/color_vert.spv\"" >> ${FILE}
echo "#define file_color_frag_spv \"${WORKDIR}/src/shaders/color_frag.spv\"" >> ${FILE}
echo "#define file_vertex_color_vert_spv \"${WORKDIR}/src/shaders/vertex_color_vert.spv\"" >> ${FILE}
echo "#define file_vertex_color_frag_spv \"${WORKDIR}/src/shaders/vertex_color_frag.spv\"" >> ${FILE}
echo "#define file_sky_hdr_vert_spv \"${WORKDIR}/src/shaders/sky_hdr_vert.spv\"" >> ${FILE}
echo "#define file_sky_hdr_frag_spv \"${WORKDIR}/src/shaders/sky_hdr_frag.spv\"" >> ${FILE}
echo "#define file_pbr_vert_spv \"${WORKDIR}/src/shaders/pbr_vert.spv\"" >> ${FILE}
echo "#define file_pbr_frag_spv \"${WORKDIR}/src/shaders/pbr_frag.spv\"" >> ${FILE}
echo "#define file_shadow_vert_spv \"${WORKDIR}/src/shaders/shadow_vert.spv\"" >> ${FILE}
echo "#define file_pbr_shadow_frag_spv \"${WORKDIR}/src/shaders/pbr_shadow_frag.spv\"" >> ${FILE}
echo "#define file_decal_vert_spv \"${WORKDIR}/src/shaders/decal_vert.spv\"" >> ${FILE}

echo "#define file_terrain_vert_spv \"${WORKDIR}/src/shaders/terrain_vert.spv\"" >> ${FILE}
echo "#define file_terrain_frag_spv \"${WORKDIR}/src/shaders/terrain_frag.spv\"" >> ${FILE}

echo "#define file_sky_vert_spv \"${WORKDIR}/src/shaders/sky_vert.spv\"" >> ${FILE}
echo "#define file_sky_frag_spv \"${WORKDIR}/src/shaders/sky_frag.spv\"" >> ${FILE}

echo "#define file_water_vert_spv \"${WORKDIR}/src/shaders/water_vert.spv\"" >> ${FILE}
echo "#define file_water_frag_spv \"${WORKDIR}/src/shaders/water_frag.spv\"" >> ${FILE}
echo "#define file_ui_vert_spv \"${WORKDIR}/src/shaders/ui_vert.spv\"" >> ${FILE}
echo "#define file_ui_frag_spv \"${WORKDIR}/src/shaders/ui_frag.spv\"" >> ${FILE}

echo "#define file_building_vert_spv \"${WORKDIR}/src/shaders/building_vert.spv\"" >> ${FILE}
echo "#define file_building_frag_spv \"${WORKDIR}/src/shaders/building_frag.spv\"" >> ${FILE}

echo "#define file_skinned_spv \"${WORKDIR}/src/shaders/skinned.spv\"" >> ${FILE}

echo "#endif" >> ${FILE}





