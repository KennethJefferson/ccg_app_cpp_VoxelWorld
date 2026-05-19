#version 450

layout(location = 0) in vec3 inNormal;
layout(location = 1) in vec3 inColor;

layout(location = 0) out vec4 outColor;

void main() {
    vec3 lightDir = normalize(vec3(0.4, 1.0, 0.25));
    float ndl = max(dot(normalize(inNormal), lightDir), 0.15);
    outColor = vec4(inColor * ndl, 1.0);
}