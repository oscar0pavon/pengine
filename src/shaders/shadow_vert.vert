#version 450

layout(push_constant) uniform Caster {
    mat4 light_model;
} caster;

layout(location = 0) in vec3 position;

void main() {
    gl_Position = caster.light_model * vec4(position, 1.0);
}
